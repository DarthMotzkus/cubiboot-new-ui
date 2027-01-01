#include "tweaks.h"

#include <ogc/gx.h>
#include <string.h>
#include "../flippy_sync.h"

#ifndef IPL_CODE
#include <gccore.h>
#include "../descrambler.h"
#include "../ipl.h"
#include "../elf.h"
#include "../print.h"
#include "../boot/ssaram.h"
#include "../crc32.h"
#include "../sd.h"
#else
#include "../boot.h"
#include "../gc_dvd.h"
#include "../time.h"
#include "../attr.h"
#include "../dolphin_arq.h"
#include "../usbgecko.h"
#endif


#ifdef IPL_CODE
static bool found_swiss = false;

void emu_update_boot() {
    dvd_custom_open_flash("/swiss-gc.dol", FILE_ENTRY_TYPE_FILE, 0);
    file_status_t* status = dvd_custom_status();
    found_swiss = (status != NULL && status->result == 0);
    dvd_custom_close(status->fd);
}

bool emu_can_boot(gm_file_entry_t *entry) {
    switch (entry->type) {
        case GM_FILE_TYPE_GAME:
        case GM_FILE_TYPE_PROGRAM:
        case GM_FILE_TYPE_APP:
            // Everything is booted by chainloading Swiss, so without it nothing runs --
            // except Swiss itself, which needs no chainloader. That exception matters: a
            // card carrying Swiss only as an app, with no swiss-gc.dol at the root, would
            // otherwise refuse to launch the one thing that could fix it.
            return found_swiss || is_swiss(entry->path);
        default:
            return true;
    }
}

extern void draw_info_box(u16 width, u16 height, u16 center_x, u16 center_y, u8 alpha, GXColor* top_color, GXColor* bottom_color);
extern void draw_text(char* s, s16 size, u16 x, u16 y, GXColor* color);

void emu_draw_boot_error(gm_file_type_t type, u8 ui_alpha) {
    GXColor white = {0xFF, 0xFF, 0xFF, ui_alpha};
    GXColor error_top = {0xd4, 0x2c, 0x2c, 0xc8};
    GXColor error_bottom = {0x8b, 0x00, 0x50, 0xb4}; 

    draw_info_box(0x1A00, 0x7E0, 0x1230, 0x6F0, ui_alpha, &error_top, &error_bottom);
    draw_text("File not found: swiss-gc.dol", 24, 170, 100 - 20, &white);
    draw_text("Download swiss, rename to swiss-gc.dol", 18, 170, 155 - 20, &white);
    draw_text("and place it on the SD card", 18, 170, 190 - 20, &white);
}

bool emu_has_dvd() {
    dvd_reset();
    udelay(10 * 1000);

    if (dvd_read_id() != 0 || dvd_get_error() != 0) {
        dvd_stop_motor();
        return false;
    }

    return true;
}


// ---- banner cache (ARAM) ----------------------------------------------------------------
//
// Keyed by the FILE, not by the disc header. The header identity (game id + disc number +
// version) is shared by a game and every ROM hack, translation or re-bannered dump of it,
// and all of those used to come back with whichever banner was cached first. Swiss shows
// each file its own banner; so does this now. The key is a hash of the entry's path: unique
// per file and stable for the session. The cache lives in RAM only, so a file replaced on
// the card between boots can never be a stale hit.
//
// The DMA waits are bounded. The busy flag is cleared by the ARQ callback, i.e. by the
// DSP/ARAM interrupt of the stock BIOS. Spinning on it without a limit was the one wait in
// the menu that could never end, and the enum thread stuck in it -- with the menu thread
// then blocking in OSJoinThread -- looks exactly like a frozen list. On a timeout the cache
// is switched off for the rest of the session (a late callback would otherwise race the
// next request's flag) and every banner is simply read from the card instead.

#define BNR_CACHE_DMA_TIMEOUT_MS 500

static bool bnr_cache_broken = false;

static volatile bool bnr_store_bsy = false;
static void bnr_cache_store_cb(u32 arq_request_ptr) {
    bnr_store_bsy = false;
}

static bool bnr_cache_store(BNR* bnr, u32 aram_offset) {
    custom_OSReport("Store banner at: 0x%x\n", aram_offset);
    static ARQRequest req;
    u32 owner = make_type('I', 'X', 'X', 'S');
    u32 type = ARAM_DIR_MRAM_TO_ARAM;
    u32 priority = ARQ_PRIORITY_LOW;
    u32 source = (u32)bnr;
    u32 dest = aram_offset;
    u32 length = sizeof(BNR);

    bnr_store_bsy = true;
    DCFlushRange(bnr, sizeof(BNR));
    dolphin_ARQPostRequest(&req, owner, type, priority, source, dest, length, &bnr_cache_store_cb);
    u64 start = gettime();
    while (bnr_store_bsy) {
        if (diff_msec(start, gettime()) > BNR_CACHE_DMA_TIMEOUT_MS) {
            custom_OSReport("ERROR: banner cache store timed out, cache disabled\n");
            bnr_cache_broken = true;
            return false;
        }
        OSYieldThread();
    }
    return true;
}

static volatile bool bnr_load_bsy = false;
static void bnr_cache_load_cb(u32 arq_request_ptr) {
    bnr_load_bsy = false;
}

static bool bnr_cache_load(BNR* bnr, u32 aram_offset) {
    custom_OSReport("Load banner from: 0x%x\n", aram_offset);
    static ARQRequest req;
    u32 owner = make_type('I', 'X', 'X', 'L');
    u32 type = ARAM_DIR_ARAM_TO_MRAM;
    u32 priority = ARQ_PRIORITY_LOW;
    u32 source = aram_offset;
    u32 dest = (u32)bnr;
    u32 length = sizeof(BNR);

    bnr_load_bsy = true;
    dolphin_ARQPostRequest(&req, owner, type, priority, source, dest, length, &bnr_cache_load_cb);
    u64 start = gettime();
    while (bnr_load_bsy) {
        if (diff_msec(start, gettime()) > BNR_CACHE_DMA_TIMEOUT_MS) {
            custom_OSReport("ERROR: banner cache load timed out, cache disabled\n");
            bnr_cache_broken = true;
            return false;
        }
        OSYieldThread();
    }
    DCFlushRange(bnr, sizeof(BNR));
    return true;
}

#define BNR_CACHE_SIZE 1024

typedef struct {
    u32 key; // bnr_cache_key(path)
    u32 aram_offset;
    bool valid;
} bnr_cache_entry_t;

static bnr_cache_entry_t bnr_cache[BNR_CACHE_SIZE] = {0};
static u32 bnr_cache_next_index = 0;

// FNV-1a over the path. 32 bits is plenty for a few thousand files; a collision would
// only show the wrong banner for the session, never corrupt anything.
u32 bnr_cache_key(const char *path) {
    u32 h = 2166136261u;
    while (*path) {
        h ^= (u8)*path++;
        h *= 16777619u;
    }
    return h;
}

static inline bool bnr_cache_entry_matches(const bnr_cache_entry_t* e, u32 key) {
    return e->valid && e->key == key;
}

bool bnr_cache_get(u32 key, BNR* bnr) {
    if (bnr_cache_broken) return false;
    for (int i = 0; i < BNR_CACHE_SIZE; i++) {
        if (bnr_cache_entry_matches(&bnr_cache[i], key)) {
            return bnr_cache_load(bnr, bnr_cache[i].aram_offset);
        }
    }

    return false;
}

void bnr_cache_put(u32 key, BNR* bnr) {
    if (bnr_cache_broken) return;
    for (int i = 0; i < BNR_CACHE_SIZE; i++) {
        if (bnr_cache_entry_matches(&bnr_cache[i], key)) {
            return;
        }
    }

    bnr_cache_entry_t* entry = &bnr_cache[bnr_cache_next_index];
    entry->valid = false;
    entry->key = key;
    entry->aram_offset = (16 * 1024 * 1024) - (sizeof(BNR) * (bnr_cache_next_index + 1));
    if (!bnr_cache_store(bnr, entry->aram_offset)) return;
    entry->valid = true;

    bnr_cache_next_index = (bnr_cache_next_index + 1) % BNR_CACHE_SIZE;
}

#else

#define IPL_ROM_FONT_SJIS	0x1AFF00
#define DECRYPT_START		0x100

#define IPL_SIZE 0x200000
#define BS2_START_OFFSET 0x800
#define BS2_CODE_OFFSET (BS2_START_OFFSET + 0x20)
#define BS2_BASE_ADDR 0x81300000

extern void __SYS_ReadROM(void* buf, u32 len, u32 offset);

static u32 bs2_size = IPL_SIZE - BS2_CODE_OFFSET;
static u8 *bs2 = (u8*)(BS2_BASE_ADDR);

void ensure_ipl_loaded(uint8_t* bios_buffer) {
    ipl_metadata_t* metadata = (void*)0x81500000 - sizeof(ipl_metadata_t);
    if (metadata->magic == 0xC0DE)
        return;

    memset(metadata, 0, sizeof(ipl_metadata_t));

    const char* bios_path = "/ipl.bin";
    if (get_file_size(bios_path) != IPL_SIZE || load_file_buffer(bios_path, bios_buffer)) {
        __SYS_ReadROM(bios_buffer, IPL_SIZE, 0);
    }
    Descrambler(bios_buffer + DECRYPT_START, IPL_ROM_FONT_SJIS - DECRYPT_START);
    memcpy(bs2, bios_buffer + BS2_CODE_OFFSET, bs2_size);

    metadata->magic = 0xC0DE;
    
    u32 code_end_addr = 0;
    if (*(u32*)0x81300310 == 0x81300000)
        code_end_addr = *(u32*)0x81300324;
    else
        code_end_addr = *(u32*)0x8130039c;
    
    u32 code_size = code_end_addr - 0x81300000;
    if (code_size > IPL_SIZE)
        code_size = 0;
    metadata->code_size = code_end_addr - 0x81300000;
}

// Writes one instruction at the address the revision's linker script gives for `name`.
static void patch_ipl_instruction(Elf32_Shdr *symshdr, Elf32_Sym *syment, char *symstringdata, const char *name, u32 instruction) {
    char symbol[96];
    sprintf(symbol, "%s_%s", current_bios->reloc_prefix, name);
    u32 addr = get_symbol_value(symshdr, syment, symstringdata, symbol);
    if (addr == 0) {
        iprintf("no %s for this IPL\n", symbol);
        return;
    }
    *(u32*)addr = instruction;
}

void apply_additional_patches(Elf32_Shdr *symshdr, Elf32_Sym *syment, char *symstringdata) {
    if (current_bios == NULL)
        return;

    // disable exi probe for sd slot
    const char* dev = emu_get_device();
    if (strcmp(dev, "sda") == 0) {
        patch_ipl_instruction(symshdr, syment, symstringdata, "exi_probe_slot_a", 0x38600000); // li r3, 0
    } else if (strcmp(dev, "sdb") == 0) {
        patch_ipl_instruction(symshdr, syment, symstringdata, "exi_probe_slot_b", 0x38600000); // li r3, 0
    } else if (strcmp(dev, "sdc") == 0) {
        patch_ipl_instruction(symshdr, syment, symstringdata, "ad16_init", 0x4e800020); // blr
    }
}

#endif
