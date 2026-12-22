#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "gctypes.h"

#define __attribute_reloc__
#define __attribute_data__
#define OSReport(...) ((void)0)
#define DCFlushRange(ptr, size) ((void)0)
#define MCP_RESULT_BUSY (-1)
typedef int BOOL, OSMessageQueue, OSMessage;
typedef struct { char game_id[7]; u8 disc_num, disc_ver; } gm_extra_t;
typedef struct { gm_extra_t extra; struct { char gameName[64]; } desc; } gm_file_entry_t;
struct gcm_disk_info { char game_code[4], maker_code[2]; u8 disk_id, version; };

static int messages, probes, ids, titles, result;
static gm_file_entry_t *expected;
static int OSSendMessage(OSMessageQueue *mq, OSMessage msg, s32 flags) {
    messages++;
    return 1;
}
static int MCP_ProbeEx(int ch) { assert(ch == 0); probes++; return result; }
static int MCP_GetDeviceID(int ch, u32 *id) { *id = 0x38420101; return 0; }
static int MCP_SetDiskID(int ch, struct gcm_disk_info *di) {
    assert(ch == 0 && !memcmp(di->game_code, expected->extra.game_id, 4));
    assert(!memcmp(di->maker_code, expected->extra.game_id + 4, 2));
    assert(di->disk_id == expected->extra.disc_num && di->version == expected->extra.disc_ver);
    ids++;
    return 0;
}
static int MCP_SetDiskInfo(int ch, char *name) {
    assert(ch == 0 && !strcmp(name, expected->desc.gameName));
    titles++;
    return 0;
}
#include "gameid.inc"

int main(void) {
    gm_file_entry_t entries[] = {{{"GABE01", 0, 1}, {"First"}},
                                 {{"GCDP02", 1, 2}, {"Second"}}};
    for (int i = 0; i < 2; i++) {
        expected = &entries[i];
        mcp_set_gameid(expected);
        assert(messages == 2*i + 1);
        assert(pre_custom_card_OSSendMessage(NULL, 12, 0));
        assert(ids == i+1 && titles == i+1);
    }
    disable_mcp_select = 1;
    mcp_set_gameid(&entries[0]);
    assert(messages == 4);
    pre_custom_card_OSSendMessage(NULL, 12, 0);
    assert(probes == 2 && ids == 2 && titles == 2);
    disable_mcp_select = 0;
    result = -2; // no compatible card
    pre_custom_card_OSSendMessage(NULL, 12, 0);
    assert(probes == 3 && ids == 2 && titles == 2);
    puts("B4-B5: slot A game ID, title, disabled selection and probe failure passed");
}
