#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "mmce.h"

typedef void *EXICallback;
enum { EXI_DEVICE_0 = 0, EXI_CHANNEL_1 = 1, EXI_SPEED16MHZ = 4, EXI_SPEED_16MHZ = 4,
       EXI_READ = 0, EXI_WRITE = 1, EXI_READ_WRITE = 2,
       MMCE_RESULT_READY = 0, MMCE_RESULT_BUSY = -1 };
enum fault { OK, SILENT, REMOVE, REMOVE_DMA, SWITCH, BUSY_CARD, LOCKED };
static enum fault fault;
volatile u32 EXI[3][5];
static int slot, ticks, starts, sectors, ids, probe_result, id_result, debounce, version;
static bool locked, selected;
static int disconnect_at, reconnect_at;
enum { PRESENT = 0x1000, READY = 2 };

static void reset(int channel, enum fault scenario) {
    assert(!locked && !selected);
    slot = channel;
    fault = scenario;
    ticks = starts = sectors = ids = probe_result = id_result = disconnect_at = reconnect_at = 0;
    debounce = 301;
    version = 0x101;
    memset((void *)EXI, 0, sizeof EXI);
    EXI[slot][0] = PRESENT;
}

// One millisecond per clock sample. A hard ceiling also catches timeout regressions.
static u64 gettime(void) {
    assert(++ticks < 15000);
    if (ticks == disconnect_at) EXI[slot][0] = 0;
    if (reconnect_at && ticks == reconnect_at) {
        assert(!locked);
        EXI[slot][0] = PRESENT;
    }
    return ticks;
}
static u32 diff_msec(u64 start, u64 end) { return end - start; }
static void wait_settle(void) {}
static int EXI_Lock(int ch, int dev, EXICallback cb) {
    assert(ch == slot && dev == 0 && !locked);
    locked = fault != LOCKED;
    return locked;
}
static int EXI_Unlock(int ch) {
    assert(ch == slot && locked && !selected);
    locked = false;
    return 1;
}
static int EXI_Select(int ch, int dev, int speed) {
    assert(ch == slot && dev == 0 && locked && !selected);
    selected = true;
    return 1;
}
static int EXI_Deselect(int ch) {
    assert(ch == slot && locked && selected);
    selected = false;
    return 1;
}
static int EXI_ImmEx(int ch, void *data, u32 len, u32 mode) {
    assert(ch == slot && selected);
    u8 *cmd = data;
    if (mode == EXI_READ_WRITE) {
        if (len == 1) cmd[0] = fault == BUSY_CARD ? 0x80 : 0;
        else {
            assert(len == 4);
            memcpy(cmd, (u8[]){0x38, 0x42, version >> 8, version}, 4);
        }
        return 1;
    }
    assert(mode == EXI_WRITE);
    if (len == 8) {
        // Requests begin at LBA 0x12345678 and must resume after completed sectors.
        u8 expected[] = {0x8b, 0x20, 0x12, 0x34, 0x56, 0x78 + sectors, 0, 2 - sectors};
        assert(!memcmp(cmd, expected, sizeof expected));
        starts++;
        // Model write-one-to-clear status bits and the card's ready edge.
        EXI[ch][0] = fault == REMOVE ? 0 : fault == SILENT ? PRESENT : PRESENT | READY;
    } else if (len == 3) {
        assert(!memcmp(cmd, (u8[]){0x8b, 0x21, 0}, 3));
        EXI[ch][0] = PRESENT;
    } else {
        assert(len == 2 && ((cmd[0] == 0x83 && cmd[1] == 0) ||
                            (cmd[0] == 0x8b && cmd[1] == 0)));
    }
    return 1;
}
static bool mock_dma(exi_port port, u8 *data) {
    assert(selected && port.chn == slot && sectors < 2);
    memset(data, ++sectors, 512);
    if (fault == REMOVE_DMA) EXI[slot][0] = 0;
    else if (fault == SWITCH && sectors == 1) {
        // Change presence after the first sector's deselect, during the next wait.
        EXI[slot][0] = PRESENT;
        disconnect_at = ticks + 1;
        reconnect_at = ticks + 500;
    } else EXI[slot][0] = PRESENT | (sectors < 2 ? READY : 0);
    return true;
}

#ifdef IPL_CODE
s32 (*EXILock)(s32, s32, EXICallback) = EXI_Lock;
s32 (*EXIUnlock)(s32) = EXI_Unlock;
s32 (*EXISelect)(s32, s32, s32) = EXI_Select;
s32 (*EXIDeselect)(s32) = EXI_Deselect;
s32 (*EXIImmEx)(s32, void *, u32, u32) = EXI_ImmEx;
#else
static void usleep(int us) {}
static int MMCE_ProbeEx(int ch) {
    assert(ch == slot);
    return ticks < debounce ? MMCE_RESULT_BUSY : probe_result;
}
static int MMCE_GetDeviceID(int ch, u32 *id) {
    assert(ch == slot && ticks >= debounce);
    ids++;
    *id = 0x38420000 | version;
    return id_result;
}
static int EXI_DmaEx(int ch, void *data, u32 len, u32 mode) {
    assert(len == 512 && mode == EXI_READ);
    return mock_dma((exi_port){ch, 0}, data);
}
#endif
#include "mmce.inc"

static void read_case(enum fault scenario, bool success, int commands) {
    reset(slot, scenario);
    u8 data[1026] = {0};
    exi_port port = {slot, 0};
    assert(mmce_sd_read(port, 0x12345678, data + 1, 2) == success);
    assert(starts == commands && !locked && !selected);
    assert(!data[0] && !data[1025]);
    if (success) {
        assert(sectors == 2);
        for (int i = 1; i <= 1024; i++) assert(data[i] == (i <= 512 ? 1 : 2));
    }
    if (scenario == SILENT) assert(ticks < 500);
    if (scenario == SWITCH) assert(ticks >= reconnect_at);
    if (scenario == LOCKED || scenario == BUSY_CARD) assert(ticks >= 10000);
    assert(!mmce_sd_write(port, 0, data, 1));
}

int main(void) {
    assert(!mmce_sd_init((exi_port){2, 0}));
    assert(!mmce_sd_init((exi_port){0, 1}));
    for (int ch = 0; ch < 2; ch++) {
        exi_port port = {ch, 0};
        for (int i = 0; i < 10; i++) {
            reset(ch, OK);
            assert(mmce_sd_init(port));
#ifndef IPL_CODE
            assert(ids == 1 && ticks >= 301 && ticks < 500);
#endif
        }
        reset(ch, OK);
        version = 0x100;
        assert(!mmce_sd_init(port));
#ifdef IPL_CODE
        reset(ch, LOCKED);
        assert(!mmce_sd_init(port) && ticks >= 10000);
        read_case(BUSY_CARD, false, 0);
        read_case(SWITCH, true, 2);
#else
        reset(ch, OK);
        debounce = 999;
        assert(!mmce_sd_init(port) && !ids && ticks >= 500);
        reset(ch, OK);
        probe_result = -2;
        assert(!mmce_sd_init(port) && !ids);
        reset(ch, OK);
        id_result = -2; // real memory card, not an MMCE device
        assert(!mmce_sd_init(port) && ids == 1);
#endif
        read_case(OK, true, 1);
        read_case(LOCKED, false, 0);
        read_case(SILENT, false, 4);
        read_case(REMOVE, false, 1);
        read_case(REMOVE_DMA, false, 1);
    }
#ifdef IPL_CODE
    puts("C1 C4 C5: menu initialization, busy card, switch/resume, lock and removal passed");
#else
    puts("A5 B5 C1 C5: loader probe, rejection, missing interrupt, lock and removal passed");
#endif
}
