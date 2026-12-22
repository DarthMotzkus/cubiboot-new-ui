#include <assert.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include "ffs/ff.h"

#define GCN_ALIGNED(type) type
#define FILE_ENTRY_TYPE_FILE 1
#define iprintf(...) ((void)0)
typedef struct { int fd, result; } file_status_t;

// Fixed indices are the ABI between the loader and patched IPL.
static const char *volumes[] = {"gcldr", "sdc", "sdb", "sda", "fldrv", "mcpb", "mcpa"};
static const char *labels[] = {"ODE SD", "SD2SP2", "SLOT B SD", "SLOT A SD",
                               "FLIPPY SD", "MMCE B SD", "MMCE A SD"};
static int present, tried;
static int volume(const char *path, const char *suffix) {
    for (int i = 0; i < 7; i++) {
        char expected[64];
        snprintf(expected, sizeof expected, "%s:%s", volumes[i], suffix);
        if (!strcmp(expected, path)) {
            assert(i != 4); // FlippyDrive is native, never a FatFs volume.
            return i;
        }
    }
    assert(!"unexpected path");
    return -1;
}

FRESULT f_mount(FATFS *fs, const TCHAR *path, BYTE opt) {
    int bit = 1 << volume(path, "");
    if (!fs) return FR_OK;
    tried |= bit;
    return (present & bit) ? FR_OK : FR_NOT_READY;
}
static bool fldrv_init(void) { tried |= 1 << 4; return present & (1 << 4); }

#ifdef IPL_CODE
#define __attribute_data__
static int updates;
static void emu_update_boot(void) { updates++; }
#else
static int configs, handles, config_writes;
FRESULT f_open(FIL *fp, const TCHAR *path, BYTE mode) {
    assert(mode == FA_READ);
    if (!(configs & (1 << volume(path, "/config.ini")))) return FR_NO_FILE;
    handles++;
    return FR_OK;
}
FRESULT f_close(FIL *fp) { assert(handles == 1); handles--; return FR_OK; }
static int fldrv_open(const char *path, int type, int flags) {
    assert(!strcmp(path, "/config.ini"));
    if (!(configs & (1 << 4))) return -1;
    handles++;
    return 0;
}
static int fldrv_status(file_status_t *s) { s->fd = 42; return 0; }
static void fldrv_close(int fd) { assert(fd == 42 && handles == 1); handles--; }
static void dvd_custom_close(int fd) {}
#endif
#include "mount.inc"
#include "header.inc"

#ifdef IPL_CODE
// The IPL caches its first successful mount. Run in a fresh process per device.
int main(int argc, char **argv) {
    assert(argc == 2);
    int index = argv[1][0] - '0';
    assert(index >= 0 && index < 7);
    emu_sd_device = index;
    present = 127 ^ (1 << index);
    assert(!flippy_emu_mount() && !updates && tried == (1 << index));
    present = 127;
    assert(flippy_emu_mount() && updates == 1 && tried == (1 << index));
    assert(!strcmp(device_header_text(), labels[index]));
    assert(!strcmp(emu_get_device(), volumes[index]));
    tried = 0;
    assert(flippy_emu_mount() && !tried && updates == 1);
    assert(!passthrough);
}
#else
static void set_sram_swiss(bool sync) { assert(sync); }
static void create_swiss_config(void) { config_writes++; }
static void startup(void) {
#include "config.inc"
}

// Stop at the Swiss handoff and inspect the actual argument vector.
typedef struct { uintptr_t max_addr, entrypoint; } dol_info_t;
struct __argv { int unused; };
enum { ARGV_MAGIC, ENVP_MAGIC };
static unsigned char memory[512];
static bool apploader, launched;
static file_status_t status;
static bool is_swiss(char *path) { return false; }
static dol_info_t load_dol_file(const char *path, bool flash) {
    assert(flash && !strcmp(path, "/swiss-gc.dol"));
    return (dol_info_t){(uintptr_t)memory, (uintptr_t)memory};
}
static void dvd_custom_open_flash(const char *path, int type, int flags) {
    assert(!strcmp(path, "/swiss/patches/apploader.img"));
    status.result = apploader ? 0 : -1;
}
static file_status_t *dvd_custom_status(void) { return &status; }
static int setup_argv(const char **args, char *buf, struct __argv *dst, int magic) {
    if (magic == ENVP_MAGIC) return 0;
    char expected[80];
    snprintf(expected, sizeof expected, "Autoload=%s:/games/test.iso", volumes[emu_sd_device]);
    assert(!strcmp(args[0], "swiss-gc.dol") && !strcmp(args[1], expected));
    assert(!strcmp(args[2], "AutoBoot=Yes"));
    if (emu_sd_device == 4) assert(!strcmp(args[5], "IGRType=Reboot"));
    else if (apploader) assert(!strcmp(args[5], "IGRType=Apploader"));
    else assert(!args[5]);
    launched = true;
    return 0;
}
static void run(uintptr_t entry) { assert(launched); }
#include "swiss.inc"

static void boot(int devices, int files, int expected) {
    present = devices;
    configs = files;
    tried = config_writes = 0;
    emu_sd_device = -1;
    assert(flippy_emu_mount() == (expected >= 0));
    assert(emu_sd_device == expected && !handles);
    if (expected < 0) return;
    assert(!strcmp(emu_get_device(), volumes[expected]));
    assert(!strcmp(device_header_text(), labels[expected]));
    startup();
    assert(config_writes == (expected < 5));
}

int main(void) {
    // A1-A5, C1-C3. Probe each route with and without a config or apploader.
    for (int i = 0; i < 7; i++) {
        for (int file = 0; file <= 1; file++) {
            boot(1 << i, file << i, i);
            if (file && i < 5) assert(!(tried & 0x60));
            apploader = file;
            launched = false;
            chainload_swiss_game("/games/test.iso", passthrough);
            assert(launched);
        }
    }
    // B1-B5. A drive with config must win before any MMCE access.
    const int priority[] = {1, 2, 3, 0, 4, 5, 6};
    for (int i = 0; i < 5; i++) {
        int drive = 1 << priority[i];
        boot(drive | 0x60, drive, priority[i]);
        assert(!(tried & 0x60));
        boot(drive | 0x60, 0, priority[i]);
        emu_apply_device_order("mmce_a, mmce_b");
        assert(emu_sd_device == 6);
        emu_apply_device_order("slot_bogus, mcpb");
        assert(emu_sd_device == 5);
    }
    // All mount/config masks, including ties and configs on unavailable devices.
    for (int devices = 0; devices < 128; devices++) {
        for (int files = 0; files < 128; files++) {
            int candidates = devices & files, expected = -1;
            if (!candidates) candidates = devices;
            for (int j = 0; j < 7; j++) {
                if (candidates & (1 << priority[j])) { expected = priority[j]; break; }
            }
            boot(devices, files, expected);
        }
    }
    puts("A1-A5 B1-B5 C1-C3: 16384 routing masks, headers, config and Swiss arguments passed");
}
#endif
