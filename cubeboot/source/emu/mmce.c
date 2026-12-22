#include "mmce.h"

#include <string.h>

#ifdef IPL_CODE
#include "../usbgecko.h"
#include "../reloc.h"
#include "../time.h"
#else
#include <ogc/exi.h>
#include <ogc/mmce.h>
#include <ogc/timesupp.h>
#include <unistd.h>
#endif

// MMCE block access (FlipperMCE): raw microSD sectors through the memory card
// protocol. 0x8B 0x20 starts a read of N sectors, the device raises INT when
// a sector is ready, 0x8B 0x21 0x00 then clocks it out. The device serves the
// memory card at the same time, so writes (exclusive mode only) are not used.

#ifdef IPL_CODE
extern s32 (*EXILock)(s32 nChn, s32 nDev, EXICallback unlockCB);
extern s32 (*EXIUnlock)(s32 nChn);
extern s32 (*EXISelect)(s32 nChn, s32 nDev, s32 nFrq);
extern s32 (*EXIDeselect)(s32 nChn);
extern s32 (*EXIImmEx)(s32 nChn, void *pData, u32 nLen, u32 nMode);

extern volatile u32 EXI[3][5];
#else
static volatile u32 (*const EXI)[5] = (volatile u32 (*)[5])0xCC006800;
#endif

#define MMCE_LOCK_TIMEOUT_MS 10000

#define EXI_INT 0x002
#define EXI_EXTINT 0x800
#define EXI_EXT 0x1000
#define EXI_STATUS 0x80A

// The device needs a moment after a deselect before the next select, and
// after the 0x8B 0x21 command before the first data byte.
static void wait_settle(void) {
    for (int i = 0; i < 10000; i++) {
        asm("nop");
    }
}

#ifdef IPL_CODE
static bool mmce_native = false;
void mmce_set_native(bool native) {
    mmce_native = native;
}

// The IPL's memory card library shares the device: wait for it to finish
// (it runs from interrupts, the reads run in the IPL's DVD thread).
static bool mmce_lock(exi_port port, u64 start) {
    if (mmce_native)
        return true;

    while (!EXILock(port.chn, port.dev, NULL)) {
        if (diff_msec(start, gettime()) >= MMCE_LOCK_TIMEOUT_MS)
            return false;
        wait_settle();
    }
    return true;
}

static void mmce_unlock(exi_port port) {
    if (!mmce_native)
        EXIUnlock(port.chn);
}

static bool mmce_select(exi_port port) {
    wait_settle();
    if (mmce_native) {
        EXI[port.chn][0] = (EXI[port.chn][0] & 0x405) | ((1 << port.dev) << 7) | (EXI_SPEED_16MHZ << 4);
        return true;
    }

    return EXISelect(port.chn, port.dev, EXI_SPEED_16MHZ);
}

static bool mmce_deselect(exi_port port) {
    if (mmce_native) {
        EXI[port.chn][0] &= 0x405;
        return true;
    }
    return EXIDeselect(port.chn);
}

static uint8_t native_exi_imm_rw(exi_port port, uint8_t data) {
    EXI[port.chn][4] = data << 24;
    EXI[port.chn][3] = ((1 - 1) << 4) | (EXI_READ_WRITE << 2) | 1;
    while (EXI[port.chn][3] & 1);
    return EXI[port.chn][4] >> ((4 - 1) * 8);
}

static bool mmce_read(exi_port port, uint8_t* data, uint32_t len) {
    if (mmce_native) {
        for (int i = 0; i < len; i++)
            data[i] = native_exi_imm_rw(port, 0xFF);
        return true;
    }

    memset(data, 0xFF, len);
    return EXIImmEx(port.chn, data, len, EXI_READ_WRITE);
}

// Sector data by DMA: much shorter than immediate transfers, and the EXI lock
// (which the IPL's RTC and memory card accesses wait for) is held meanwhile.
static bool mmce_read_sector(exi_port port, uint8_t* data) {
    static uint8_t buffer[512] __attribute__((aligned(32)));

    for (int i = 0; i < sizeof(buffer); i += 32)
        asm volatile("dcbi 0,%0" : : "r"(buffer + i) : "memory");
    EXI[port.chn][1] = (u32)buffer & 0x03FFFFE0;
    EXI[port.chn][2] = sizeof(buffer);
    EXI[port.chn][3] = (EXI_READ << 2) | 3;
    while (EXI[port.chn][3] & 1);
    memcpy(data, buffer, sizeof(buffer));
    return true;
}

static bool mmce_write(exi_port port, const uint8_t* data, uint32_t len) {
    if (mmce_native) {
        for (int i = 0; i < len; i++)
            native_exi_imm_rw(port, data[i]);
        return true;
    }

    return EXIImmEx(port.chn, (uint8_t*)data, len, EXI_WRITE);
}

#endif

// The ready INT latches in the channel's EXI interrupt status. The EXI lock
// keeps the IPL's own device interrupt masked meanwhile.
static bool mmce_ready(exi_port port) {
    return EXI[port.chn][0] & EXI_INT;
}

static void mmce_clear_ready(exi_port port) {
    EXI[port.chn][0] = (EXI[port.chn][0] & (0x3FFF & ~EXI_STATUS)) | EXI_INT;
}

// The FlipperMCE drops its presence line (EXT) while it switches memory card
// images (game ID on selection). Commands get lost meanwhile, and it pulls
// INT when it is back.
static bool mmce_reconnected(exi_port port) {
    return (EXI[port.chn][0] & (EXI_EXTINT | EXI_EXT)) != EXI_EXT;
}

#ifdef IPL_CODE
// The memory card shares INT with MMCE. While the IPL's card library has a
// program/erase completion pending, INT stays low and no ready edge can come:
// let the card library finish first (same check as Swiss's MMCE patch).
static bool mmce_card_busy(exi_port port) {
    if (mmce_ready(port))
        return true;

    const uint8_t cmd[] = {0x83, 0x00};
    uint8_t status = 0xFF;
    if (!mmce_select(port))
        return true;
    mmce_write(port, cmd, sizeof(cmd));
    mmce_read(port, &status, 1);
    mmce_deselect(port);
    return (status & 0x9E) || mmce_ready(port); // busy, completion or error
}

// Lock once the device is present and idle. Waits with the lock released, so
// the IPL's RTC and memory card accesses go on (a card switch takes seconds).
static bool mmce_lock_idle(exi_port port) {
    u64 start = gettime();
    do {
        if (!mmce_lock(port, start))
            return false;
        if ((EXI[port.chn][0] & EXI_EXT) && (mmce_native || !mmce_card_busy(port)))
            return true;
        mmce_unlock(port);
        wait_settle();
    } while (diff_msec(start, gettime()) < MMCE_LOCK_TIMEOUT_MS);
    return false;
}

bool mmce_sd_init(exi_port port) {
    if (port.dev != EXI_DEVICE_0 || port.chn > EXI_CHANNEL_1)
        return false;

    const uint8_t cmd[] = {0x8B, 0x00};
    uint8_t id[4] = {0};

    if (!mmce_lock(port, gettime()))
        return false;
    if (!mmce_select(port)) {
        mmce_unlock(port);
        return false;
    }
    bool ok = mmce_write(port, cmd, sizeof(cmd)) && mmce_read(port, id, sizeof(id));
    mmce_deselect(port);
    mmce_unlock(port);

    uint16_t version = id[2] << 8 | id[3];
    return ok && id[0] == 0x38 && id[1] == 0x42 && version >= 0x0101 && version != 0xFFFF;
}

#else

bool mmce_sd_init(exi_port port) {
    if (port.dev != EXI_DEVICE_0 || port.chn > EXI_CHANNEL_1)
        return false;

    // Allow for EXI's 300 ms insertion debounce and check the card type.
    u64 start = gettime();
    s32 probe;
    while ((probe = MMCE_ProbeEx(port.chn)) == MMCE_RESULT_BUSY) {
        if (diff_msec(start, gettime()) >= 500)
            return false;
        usleep(1000);
    }
    // Exclusive mode would turn off the memory card.
    u32 id;
    return probe == MMCE_RESULT_READY &&
           MMCE_GetDeviceID(port.chn, &id) == MMCE_RESULT_READY && (u16)id >= 0x0101;
}

// MMCE_ReadSectors waits indefinitely for INT on removal or a failed read.
// Use the menu's timed sector loop with libogc2's EXI transfers in the loader.
static bool mmce_lock_idle(exi_port port) {
    u64 start = gettime();
    while (!EXI_Lock(port.chn, port.dev, NULL)) {
        if (diff_msec(start, gettime()) >= MMCE_LOCK_TIMEOUT_MS)
            return false;
        usleep(1000);
    }
    return true;
}

static void mmce_unlock(exi_port port) {
    EXI_Unlock(port.chn);
}

static bool mmce_select(exi_port port) {
    wait_settle();
    return EXI_Select(port.chn, port.dev, EXI_SPEED16MHZ);
}

static bool mmce_deselect(exi_port port) {
    return EXI_Deselect(port.chn);
}

static bool mmce_write(exi_port port, const uint8_t* data, uint32_t len) {
    return EXI_ImmEx(port.chn, (uint8_t*)data, len, EXI_WRITE);
}

static bool mmce_read_sector(exi_port port, uint8_t* data) {
    return EXI_DmaEx(port.chn, data, 512, EXI_READ);
}

#endif

static bool mmce_start_read(exi_port port, uint32_t addr, uint32_t len) {
    const uint8_t cmd[8] = {0x8B, 0x20, addr >> 24, addr >> 16, addr >> 8, addr, len >> 8, len};

    if (!mmce_select(port))
        return false;
    EXI[port.chn][0] = (EXI[port.chn][0] & (0x3FFF & ~EXI_STATUS)) | EXI_INT | EXI_EXTINT;
    bool ok = mmce_write(port, cmd, sizeof(cmd));
    return mmce_deselect(port) && ok;
}

// A command can get lost while the device still finishes the previous
// transaction (the IPL's card accesses). Its ready INT then never comes.
static bool mmce_wait_ready(exi_port port) {
    u64 start = gettime();
    while (!mmce_ready(port))
        if (diff_msec(start, gettime()) > 100)
            return false;
    return true;
}

bool mmce_sd_read(exi_port port, uint32_t addr, uint8_t* data, uint32_t len) {
    const uint8_t cmd[3] = {0x8B, 0x21, 0x00};
    int retries = 3;
    uint32_t i = 0;

    if (port.dev != EXI_DEVICE_0 || port.chn > EXI_CHANNEL_1 || !mmce_lock_idle(port))
        return false;
    bool ok = mmce_start_read(port, addr, len);
    while (ok && i < len) {
        bool ready = mmce_wait_ready(port);
        if (mmce_reconnected(port)) {
            // gone or back from a card switch: start the rest over
            mmce_unlock(port);
#ifdef IPL_CODE
            if (retries-- <= 0 || !mmce_lock_idle(port))
                return false;
            ok = mmce_start_read(port, addr + i, len - i);
            continue;
#else
            return false;
#endif
        }
        if (!ready) {
            // lost command: start the rest over (a new read replaces a pending one)
            ok = retries-- > 0 && mmce_start_read(port, addr + i, len - i);
            continue;
        }
        mmce_clear_ready(port);
        if (!mmce_select(port)) {
            ok = false;
            break;
        }
        ok = mmce_write(port, cmd, sizeof(cmd));
        wait_settle();
        ok = ok && mmce_read_sector(port, data + i * 512);
        ok = mmce_deselect(port) && ok && !mmce_reconnected(port);
        i++;
    }
    mmce_unlock(port);

    return ok;
}

bool mmce_sd_write(exi_port port, uint32_t addr, const uint8_t* data, uint32_t len) {
    return false;
}
