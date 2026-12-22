#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "ffs/ff.c"      // exercise the private get_ldnumber with the real config
#include "ffs/diskio.c"

static int backend, channel, invalidations;
enum { SD, ODE, MMCE };
static bool record(int device, int ch) { backend = device; channel = ch; return true; }
bool tsd_sd_init(exi_port p) { assert(!p.dev); return record(SD, p.chn); }
bool mmce_sd_init(exi_port p) { assert(!p.dev); return record(MMCE, p.chn); }
bool gcode_sd_init(void) { return record(ODE, -1); }
bool tsd_sd_read(exi_port p, u32 a, u8 *b, u32 n) { return tsd_sd_init(p); }
bool mmce_sd_read(exi_port p, u32 a, u8 *b, u32 n) { return mmce_sd_init(p); }
bool gcode_sd_read(u32 a, u8 *b, u32 n) { return gcode_sd_init(); }
bool tsd_sd_write(exi_port p, u32 a, const u8 *b, u32 n) { return tsd_sd_init(p); }
bool mmce_sd_write(exi_port p, u32 a, const u8 *b, u32 n) { mmce_sd_init(p); return false; }
bool gcode_sd_write(u32 a, const u8 *b, u32 n) { gcode_sd_init(); return false; }
void sector_cache_invalidate(void) { invalidations++; }
DRESULT sector_cache_read(BYTE d, BYTE *b, LBA_t a, UINT n) { return disk_read_raw(d,b,a,n); }
DRESULT sector_cache_write(BYTE d, const BYTE *b, LBA_t a, UINT n) { return disk_write_raw(d,b,a,n); }

int main(void) {
    const char *names[] = {"sda", "sdb", "sdc", "ataa", "atab", "atac",
                           "wkf", "gcldr", "ram", "mcpa", "mcpb", "mcpc"};
    assert(FF_VOLUMES == 12 && DEV_MAX == 12);
    for (int i = 0; i < 12; i++) {
        char path[40];
        snprintf(path, sizeof path, "%s:/file", names[i]);
        const char *p = path;
        assert(get_ldnumber(&p) == i && !strcmp(p, "/file"));
    }
    const char *path = "MCPB:/game.iso";
    assert(get_ldnumber(&path) == 10);
    path = "fldrv:/game.iso";
    assert(get_ldnumber(&path) == -1);

    const int routes[][3] = {{0, SD, 0}, {1, SD, 1}, {2, SD, 2},
                             {7, ODE, -1}, {9, MMCE, 0}, {10, MMCE, 1}};
    BYTE sector[512] = {0};
    for (unsigned i = 0; i < sizeof routes / sizeof *routes; i++) {
        int drive = routes[i][0], kind = routes[i][1], ch = routes[i][2];
        backend = -1;
        assert(!disk_initialize(drive) && backend == kind && channel == ch);
        assert(invalidations == i + 1);
        backend = -1;
        assert(disk_read(drive, sector, 1, 1) == RES_OK && backend == kind && channel == ch);
        backend = -1;
        assert(disk_write(drive, sector, 1, 1) == (kind == SD ? RES_OK : RES_WRPRT));
        assert(backend == kind && channel == ch);
    }
    assert(disk_initialize(DEV_MAX) == STA_NOINIT);
    assert(disk_read_raw(DEV_MAX, sector, 1, 1) == RES_PARERR);
    puts("A1-A3 C1: FatFs volume IDs, disk dispatch and EXI channels passed");
}
