#include <math.h>
#include "picolibc.h"
#include "structs.h"

#include "util.h"
#include "reloc.h"
#include "attr.h"

#include <ogc/machine/processor.h>

#include "usbgecko.h"
#include "menu.h"
#include "theme.h"
#include "grid.h"
#include "games.h"
#include "gameid.h"
#include "extruded_save_cube.h"

#include "dolphin_dvd.h"
#include "gc_dvd.h"

#include "dir_tex_bin.h"
#include "dol_tex_bin.h"
#include "zbtn_tex_bin.h"
#include "font.h"
#include "boot.h"
#include "emu/ipl_rev.h"
#include "os.h"

#include "time.h"

// TODO: this is all zeros except for one BNRDesc, so replace it with a sparse version
#include "default_opening_bin.h"
#include "gcm.h"
#include "bnr.h"

#include "emu/tweaks.h"
#include "emu/drive_probe.h"
#include "prompt.h"
#include "pad_motor.h"

// for setup
__attribute_reloc__ void (*menu_alpha_setup)();

// for custom menus
__attribute_reloc__ void (*prep_text_mode)();
__attribute_reloc__ void (*gx_draw_text)(u16 index, text_group* text, text_draw_group* text_draw, GXColor* color);
__attribute_reloc__ void (*setup_gameselect_menu)(u8 alpha_0, u8 alpha_1, u8 alpha_2);
__attribute_reloc__ void (*stock_gameselect_init)(u32 initialize_assets);
__attribute_reloc__ s32 (*stock_gameselect_input)();
__attribute_reloc__ GXColorS10 *(*get_save_color)(u32 color_index, s32 save_type);
__attribute_reloc__ void (*setup_gameselect_anim)();
__attribute_reloc__ void (*setup_cube_anim)();
__attribute_reloc__ model_data *save_icon;
__attribute_reloc__ model_data *save_empty;

// for audio
__attribute_reloc__ void (*Jac_PlaySe)(u32);
__attribute_reloc__ void (*Jac_StopSoundAll)();

// for model gx
__attribute_reloc__ void (*model_init)(model* m, int process);
__attribute_reloc__ void (*draw_model)(model* m);
__attribute_reloc__ void (*draw_partial)(model* m, model_part* part);
__attribute_reloc__ void (*change_model)(model* m);

// for menu elements
__attribute_reloc__ void (*draw_grid)(Mtx position, u8 alpha);
__attribute_reloc__ void (*draw_box)(u32 index, box_draw_group* header, GXColor* texa, int inside_x, int inside_y, int inside_width, int inside_height);
__attribute_reloc__ void (*draw_start_info)(u8 alpha);
__attribute_reloc__ void (*draw_menu_banner_info)(void *blob, u8 alpha);
__attribute_reloc__ void (*draw_start_anim)(u8 alpha);
__attribute_reloc__ void (*draw_blob_fixed)(void *blob_ptr, void *blob_a, void *blob_b, GXColor *color);
__attribute_reloc__ void (*draw_blob_text)(u32 type, void *blob, GXColor *color, char *str, s32 len);
__attribute_reloc__ void (*draw_blob_text_long)(u32 type, void *blob, GXColor *color, char *str, s32 len);
__attribute_reloc__ void (*draw_blob_border)(u32 type, void *blob, GXColor *color);
__attribute_reloc__ void (*draw_blob_tex)(u32 type, void *blob, GXColor *color, tex_data *dat);
__attribute_reloc__ void (*setup_tex_draw)(s32 unk0, s32 unk1, s32 unk2);
__attribute_reloc__ void (*draw_named_tex)(u32 type, void *blob, GXColor *color, s16 x, s16 y);

// unknown blob (from memcard menu)
__attribute_reloc__ void **ptr_menu_blob;
__attribute_data__ void *menu_blob = NULL;

// unknown blobs (from gameselect menu)
__attribute_reloc__ void *game_blob_text;
__attribute_reloc__ void **ptr_game_blob_a;
__attribute_data__ void *game_blob_a = NULL;
__attribute_reloc__ void **ptr_game_blob_b;
__attribute_data__ void *game_blob_b = NULL;

// for camera gx
__attribute_reloc__ void (*set_obj_pos)(model* m, MtxP matrix, guVector vector);
__attribute_reloc__ void (*set_obj_cam)(model* m, MtxP matrix);
__attribute_reloc__ MtxP (*get_camera_mtx)();

// helpers
__attribute_reloc__ f32 (*fast_sin)(s16 deg);
__attribute_reloc__ f32 (*fast_cos)(s16 deg);
__attribute_reloc__ void (*apply_save_rot)(s32 x, s32 y, s32 z, Mtx matrix);
__attribute_reloc__ u32 *bs2start_ready;
__attribute_reloc__ u32 *banner_pointer;
__attribute_reloc__ u32 *banner_ready;

// The disc's own banner, read by Cubiboot and handed to the stock renderer. In lowmem
// because it is 8 KiB and nothing loads a game over it any more on this path.
__attribute_aligned_data_lowmem__ static BNR disc_banner;

__attribute_data__ static u32 stock_banner_pointer = 0;
__attribute_data__ static u32 stock_banner_cached_ready = 0;
__attribute_data__ static bool stock_disc_lid_opened = true;

// Frames the cover has read open for, between reads. The cover register is not trustworthy
// frame by frame (see stock_disc_tick), so an open only counts once it holds.
#define LID_OPEN_FRAMES 8 // ~0.13s; a lid a hand opened stays open for far longer
__attribute_data__ static int stock_disc_lid_frames = 0;

// States the stock disc screen renders from. Cubiboot reports these itself instead of
// running the IPL's disc machine, so the screen animates a read, then shows the banner --
// with no apploader stage in between to load a game over Cubiboot's own memory.
#define STOCK_DVD_STATE_READY   16 // banner + PRESS START
#define STOCK_DVD_STATE_READING 13 // "Reading disc..."
#define STOCK_DVD_STATE_NO_DISC 18 // "Please insert a NINTENDO GAMECUBE DISC."

__attribute_data__ u32 stock_disc_state = STOCK_DVD_STATE_NO_DISC;
__attribute_data__ static bool stock_disc_reading = false;

// Called from bs2tick() every frame while the disc screen is up, in place of the IPL's own
// disc machine. Advances the banner read and returns the state the screen should draw.
__attribute_used__ u32 stock_disc_tick(void) {
    if (stock_disc_reading) {
        int result = disc_banner_poll();
        if (result > 0) {
            *banner_pointer = (u32)&disc_banner;
            *banner_ready = 1;
            stock_banner_cached_ready = 1;
            stock_disc_state = STOCK_DVD_STATE_READY;
            stock_disc_reading = false;
            gm_start_thread(game_enum_path[0] ? game_enum_path : NULL);
        } else if (result < 0) {
            stock_disc_state = STOCK_DVD_STATE_NO_DISC;
            stock_disc_reading = false;
            gm_start_thread(game_enum_path[0] ? game_enum_path : NULL);
        }
    } else if (dvd_cover_status()) {
        // Inserting or swapping a disc means opening the lid, so that is the event this
        // screen watches -- but the cover register is only read BETWEEN reads, and an open
        // only counts once it has held for LID_OPEN_FRAMES. Both halves are needed:
        // disc_banner_start() resets the drive interface (dvd_reset), and a drive that has
        // just been reset reports its cover as OPEN until it re-asserts the line. Sampling
        // through a read therefore saw an open that never happened, took it for a disc
        // swap, and started another read on the next closed frame -- forever. That loop
        // also reset the drive every couple of seconds, which is why the disc was never
        // recognised: it never got to finish spinning up.
        if (++stock_disc_lid_frames >= LID_OPEN_FRAMES) stock_disc_lid_opened = true;
    } else {
        stock_disc_lid_frames = 0;

        if (stock_disc_lid_opened) {
            // The lid was opened and is closed again, so whatever the screen is showing
            // belongs to the disc that was in there before. Read the new one, exactly as the
            // Z press does. Without this the screen keeps the stale banner -- or stays on
            // "Please insert a NINTENDO GAMECUBE DISC" with the disc already in the tray --
            // until the user leaves and comes back: Cubiboot drives this screen itself, and
            // the IPL's own disc machine, which is what used to watch the lid, is
            // deliberately not running (see bs2tick).
            stock_disc_lid_opened = false;

            // Same handover as the Z press, and required for the same reason: the read takes
            // the drive into bypass, which points the whole file layer at raw disc sectors,
            // so the enumeration thread -- restarted above when the previous read finished
            // -- has to be off the device first.
            gm_deinit_thread();
            disc_banner_start(&disc_banner);

            *banner_ready = 0;
            stock_banner_cached_ready = 0;
            stock_disc_state = STOCK_DVD_STATE_READING;
            stock_disc_reading = true;
        }
    }

    return stock_disc_state;
}

// The stock IPL has two functions that draw banner text, both patched to call through the
// wrappers below (see patch.s): draw_start_info, the Game Play screen's title, maker and
// description, and draw_menu_banner_info, the short name and maker on the main menu's
// Game Play panel -- which is what the boot-out animation after START passes through. The
// IPL only decodes Shift-JIS while its language is Japanese, and Cubiboot forces English on
// NTSC, so a Japanese disc's text came out as Latin-1 garbage. Only these calls switch: the
// screens' own strings ("Game Play", PRESS START) keep the menu's font.
static bool stock_banner_sjis(void) {
    // The panel also draws Cubiboot's default banner, which is plain ASCII. BNR1 only: a
    // BNR2 banner's text is picked per language, and on PAL 1.0/1.2 that index is
    // current_lang - 4, which LANG_JPN would send 640 bytes before the text. Japanese
    // discs ship BNR1, and BNR2 has no Japanese block anyway.
    return *banner_pointer == (u32)&disc_banner &&
           *(u32 *)disc_banner.magic == BANNER_MAGIC_1 &&
           disc_banner_sjis();
}

__attribute_used__ void stock_draw_start_info(u8 alpha) {
    if (!stock_banner_sjis()) {
        draw_start_info(alpha);
        return;
    }

    switch_lang_jpn();
    draw_start_info(alpha);
    switch_lang_orig();
}

__attribute_used__ void stock_draw_menu_banner_info(void *blob, u8 alpha) {
    if (!stock_banner_sjis()) {
        draw_menu_banner_info(blob, alpha);
        return;
    }

    switch_lang_jpn();
    draw_menu_banner_info(blob, alpha);
    switch_lang_orig();
}

typedef struct {
    f32 scale;
    f32 opacity;
    Mtx m;
} position_t;

static position_t icons_positions[MAX_COLUMNS_PER_LINE];

typedef struct {
    s32 rot_diff_x;
    s32 rot_diff_y;
    s32 rot_diff_z;

    f32 move_diff_y;
    f32 move_diff_z;
} selected_mod_t;

static selected_mod_t selected_icon_mod;

// Define constants for max dimensions
void setup_icon_positions();

__attribute__((aligned(4))) static tex_data icon_texture;
__attribute__((aligned(4))) static tex_data banner_texture;
__attribute__((aligned(4))) static tex_data zbtn_texture; // header Z pill, see draw_z_button

void draw_text(char *s, s16 size, u16 x, u16 y, GXColor *color) {
    static struct {
        text_group group;
        text_metadata metadata;
        char contents[255];
    } text = {
        .group = {
            .type = make_type('S','T','H','0'),
            .arr_size = 1, // arr size
        },
        .metadata = {
            .draw_metadata_index = 0,
            .text_data_offset = sizeof(text_metadata),
        },
    };

    static struct {
        text_draw_group group;
        text_draw_metadata metadata;
    } draw = {
        .group = {
            .type = make_type('G','L','H','0'),
            .metadata_offset = sizeof(text_draw_group),
        },
        .metadata = {
            .type = make_type('m','e','s','g'),
            .x = 0, // x position
            .y = 0, // y position
            .y_align = TEXT_ALIGN_CENTER,
            .x_align = TEXT_ALIGN_TOP,
            .letter_spacing = -1,
            .line_spacing = 0,
            .size = 0,
            .border_obj = 0xffff,
        }
    };

    strcpy(text.contents, s);

    draw.metadata.size = draw.metadata.line_spacing = size;
    draw.metadata.x = (x + 64) * 20;
    draw.metadata.y = (y + 64) * 10;

    gx_draw_text(0, &text.group, &draw.group, color);
}

__attribute_data__ u16 anim_step = 0;

__attribute_data__ GXColorS10 *menu_color_icon;
__attribute_data__ GXColorS10 *menu_color_icon_sel;

__attribute_data__ GXColorS10 *menu_color_empty;
__attribute_data__ GXColorS10 *menu_color_empty_sel;

// Filled in from the stock palette when config.ini asks for a custom cube color. The stock
// shades themselves are shared with the memory card menu and must not be written through, so
// the recolored copies live here instead. Indexed by SAVE_ICON_SEL / SAVE_ICON /
// SAVE_EMPTY_SEL / SAVE_EMPTY, and in .data because GX reads them every frame.
__attribute_data__ static GXColorS10 themed_cube_colors[4];

__attribute_data__ model global_textured_icon = {};
__attribute_data__ model global_empty_icon = {};
// __attribute_data__ BNR global_start_banner = {};

// pointers
model *textured_icon = &global_textured_icon;
model *empty_icon = &global_empty_icon;

void set_empty_icon_selected() {
    empty_icon->data->mat[0].tev_color[0] = menu_color_empty_sel;
    empty_icon->data->mat[1].tev_color[0] = menu_color_empty_sel;
}

void set_empty_icon_unselected() {
    empty_icon->data->mat[0].tev_color[0] = menu_color_empty;
    empty_icon->data->mat[1].tev_color[0] = menu_color_empty;
}

void set_textured_icon_selected() {
    textured_icon->data->mat[0].tev_color[0] = menu_color_icon_sel;
    textured_icon->data->mat[2].tev_color[0] = menu_color_icon_sel;
}

void set_textured_icon_unselected() {
    textured_icon->data->mat[0].tev_color[0] = menu_color_icon;
    textured_icon->data->mat[2].tev_color[0] = menu_color_icon;
}

__attribute_used__ void custom_gameselect_init() {
    if (stock_banner_pointer == 0) {
        stock_banner_pointer = *banner_pointer;
    }

    // default banner
    *banner_pointer = (u32)&default_opening_bin[0];
    *banner_ready = 1;

    // menu setup
    menu_blob = *ptr_menu_blob;
    game_blob_a = *ptr_game_blob_a;
    game_blob_b = *ptr_game_blob_b;


    // if (*banner_pointer) {
    //     char *names[] = {"blue", "green", "yellow", "orange", "red", "purple"};
    //     u32 colors[] = {SAVE_COLOR_BLUE, SAVE_COLOR_GREEN, SAVE_COLOR_YELLOW, SAVE_COLOR_ORANGE, SAVE_COLOR_RED, SAVE_COLOR_PURPLE};
    //     for (int i = 0; i < countof(colors); i++) {
    //         u32 color_num = colors[i];
    //         u32 color_index = 1 << (10 + 3 + color_num);
    //         GXColorS10 *color_bright = get_save_color(color_index, SAVE_ICON);
    //         GXColorS10 *color_bright_seleted = get_save_color(color_index, SAVE_ICON_SEL);
    //         GXColorS10 *color_dim = get_save_color(color_index, SAVE_EMPTY);
    //         GXColorS10 *color_dim_selected = get_save_color(color_index, SAVE_EMPTY_SEL);
    //         OSReport("color = %s\n", names[i]);

    //         DUMP_COLOR(color_bright);
    //         DUMP_COLOR(color_bright_seleted);
    //         DUMP_COLOR(color_dim);
    //         DUMP_COLOR(color_dim_selected);
    //     }

    //     while(1);
    // }

    // colors
    u32 color_num = theme_get_cube_palette();
    u32 color_index = 1 << (10 + 3 + color_num);

    const GXColorS10 *stock_colors[4];
    stock_colors[SAVE_ICON] = get_save_color(color_index, SAVE_ICON);
    stock_colors[SAVE_ICON_SEL] = get_save_color(color_index, SAVE_ICON_SEL);
    stock_colors[SAVE_EMPTY] = get_save_color(color_index, SAVE_EMPTY);
    stock_colors[SAVE_EMPTY_SEL] = get_save_color(color_index, SAVE_EMPTY_SEL);

    if (theme_tint_cube_colors(stock_colors, themed_cube_colors)) {
        menu_color_icon = &themed_cube_colors[SAVE_ICON];
        menu_color_icon_sel = &themed_cube_colors[SAVE_ICON_SEL];
        menu_color_empty = &themed_cube_colors[SAVE_EMPTY];
        menu_color_empty_sel = &themed_cube_colors[SAVE_EMPTY_SEL];
    } else {
        menu_color_icon = (GXColorS10*)stock_colors[SAVE_ICON];
        menu_color_icon_sel = (GXColorS10*)stock_colors[SAVE_ICON_SEL];
        menu_color_empty = (GXColorS10*)stock_colors[SAVE_EMPTY];
        menu_color_empty_sel = (GXColorS10*)stock_colors[SAVE_EMPTY_SEL];
    }

    // DUMP_COLOR(menu_color_icon);
    // DUMP_COLOR(menu_color_icon_sel);
    // DUMP_COLOR(menu_color_empty);
    // DUMP_COLOR(menu_color_empty_sel);

    // empty icon
    empty_icon->data = save_empty;
    model_init(empty_icon, 0);
    set_empty_icon_unselected();

    // textured icon
    textured_icon->data = save_icon;
    model_init(textured_icon, 0);
    set_textured_icon_unselected();

    // change the texture format (disc scans)
    tex_data *textured_icon_tex = &textured_icon->data->tex->dat[1];
    textured_icon_tex->format = GX_TF_RGB5A3;
    textured_icon_tex->width = 64;
    textured_icon_tex->height = 64;

    // icon texture
    icon_texture.format = GX_TF_RGB5A3;
    icon_texture.width = 32;
    icon_texture.height = 32;

    icon_texture.lodbias = 0; // used by GX_InitTexObjLOD
    icon_texture.index = 0x00;

    icon_texture.unk1 = 0x00;
    icon_texture.unk2 = 0x00;
    icon_texture.unk3 = 0x00;
    icon_texture.unk4 = 0x00;
    icon_texture.unk5 = 0x00;
    icon_texture.unk6 = 0x00;
    icon_texture.unk7 = 0x01; // used by GX_InitTexObjLOD
    icon_texture.unk8 = 0x01; // used by GX_InitTexObjLOD
    icon_texture.unk9 = 0x00;
    icon_texture.unk10 = 0x00;

    // Z button pill in the header (see draw_z_button)
    zbtn_texture.format = GX_TF_RGB5A3;
    zbtn_texture.width = 64;
    zbtn_texture.height = 32;
    zbtn_texture.lodbias = 0;
    zbtn_texture.index = 0x00;
    zbtn_texture.unk7 = 0x01;
    zbtn_texture.unk8 = 0x01;

    // banner image
    banner_texture.format = GX_TF_RGB5A3;
    banner_texture.width = 96;
    banner_texture.height = 32;

    banner_texture.lodbias = 0; // used by GX_InitTexObjLOD
    banner_texture.index = 0x00;

    banner_texture.unk1 = 0x00;
    banner_texture.unk2 = 0x00;
    banner_texture.unk3 = 0x00;
    banner_texture.unk4 = 0x00;
    banner_texture.unk5 = 0x00;
    banner_texture.unk6 = 0x00;
    banner_texture.unk7 = 0x01; // used by GX_InitTexObjLOD
    banner_texture.unk8 = 0x01; // used by GX_InitTexObjLOD
    banner_texture.unk9 = 0x00;
    banner_texture.unk10 = 0x00;

    set_up_extruded_cube_vertices(save_icon, save_empty);

    // // init anim list
    // ????

    // icon positions
    setup_icon_positions();
}

int selected_slot = 0;
int top_line_num = 0;

static bool using_extruded_cubes() {
    return menu_grid_type == MENU_GRID_BANNERS || menu_grid_type == MENU_GRID_SMALL_BANNERS;
}

__attribute_used__ void draw_save_icon(position_t *pos, u32 slot_num, u8 alpha, bool selected) {
    f32 sc = pos->scale;
    guVector scale = {sc, sc, sc};
    bool use_extruded_models = using_extruded_cubes();

    if (menu_grid_type == MENU_GRID_SMALL_BANNERS) {
        scale.x *= 0.75f;
        scale.y *= 0.75f;
        scale.z *= 0.75f;
    }

    bool has_texture = false;
    gm_file_entry_t *entry = gm_get_game_entry(slot_num);
    if (entry != NULL) {
        if (entry->type == GM_FILE_TYPE_PROGRAM || entry->type == GM_FILE_TYPE_DIRECTORY) {
            has_texture = true;
        } else if (entry->asset.use_banner && entry->asset.banner.state == GM_LOAD_STATE_LOADED) {
            has_texture = true;
        } else if (entry->asset.icon.state == GM_LOAD_STATE_LOADED) {
            has_texture = true;
        }
    }

    model *m = NULL;
    if (has_texture) {
        m = textured_icon;
        if (selected) {
            set_textured_icon_selected();
        } else {
            set_textured_icon_unselected();
        }
    } else {
        m = empty_icon;
        if (selected) {
            set_empty_icon_selected();
        } else {
            set_empty_icon_unselected();
        }
    }

    if (use_extruded_models) {
        use_extruded_save_cubes(textured_icon->data, empty_icon->data);
    }

    // setup camera
    set_obj_pos(m, pos->m, scale);
    set_obj_cam(m, get_camera_mtx());
    change_model(m);

    // draw icon
    m->alpha = (u8)((f32)alpha * pos->opacity);
    if (has_texture) {
        // cube
        draw_partial(m, &m->data->parts[2]);
        draw_partial(m, &m->data->parts[10]);

        // icon
        tex_data *icon_tex = &m->data->tex->dat[1];
        if (entry->type == GM_FILE_TYPE_PROGRAM || entry->type == GM_FILE_TYPE_DIRECTORY || entry->asset.icon.state != GM_LOAD_STATE_NONE) {
            u32 target_texture_data = 0;
            if (entry->asset.icon.state == GM_LOAD_STATE_NONE) {
                const uint8_t *default_icon = entry->type == GM_FILE_TYPE_DIRECTORY ? &dir_tex_bin[0] : &dol_tex_bin[0];
                target_texture_data = (u32)default_icon;
            } else {
                target_texture_data = (u32)entry->asset.icon.buf->data;
            }

            s32 desired_offset = (s32)((u32)target_texture_data - (u32)icon_tex);
            icon_tex->offset = desired_offset;
            icon_tex->format = GX_TF_RGB5A3;
            icon_tex->width = 32;
            icon_tex->height = 32;

            // Ensure that these square icons are always drawn at a square aspect ratio,
            // even when stretching the cubes to match the aspect ratio of banners
            use_original_save_cubes(textured_icon->data, empty_icon->data);
        } else {
            u16 *source_texture_data = (u16*)entry->asset.banner.buf->data;
            u32 target_texture_data = (u32)source_texture_data;

            s32 desired_offset = (s32)((u32)target_texture_data - (u32)icon_tex);
            icon_tex->offset = desired_offset;
            icon_tex->format = GX_TF_RGB5A3;
            icon_tex->width = 96;
            icon_tex->height = 32;
        }

        // TODO: instead set m->data->mat[1].texmap_index[0] = 0xFFFF
        draw_partial(m, &m->data->parts[6]);
    } else {
        draw_model(m);
    }

    use_original_save_cubes(textured_icon->data, empty_icon->data);

    return;
}

inline u16 get_border_index() {
    u16 border_index = 0;
    switch (get_ipl_revision()) {
    case IPL_NTSC_10_001:
    case IPL_NTSC_10_002:
    case IPL_NTSC_11_001:
    case IPL_NTSC_12_001:
    case IPL_NTSC_12_101:
        border_index = 0x28;
        break;
    case IPL_PAL_10_001:
    case IPL_PAL_10_002:
    case IPL_PAL_12_101:
        border_index = 0x4b;
        break;
    case IPL_MPAL_11:
        border_index = 0x12;
        break;
    default:
        break;
    }

    return border_index;
}

__attribute_used__ void draw_info_box(u16 width, u16 height, u16 center_x, u16 center_y, u8 alpha, GXColor *top_color, GXColor *bottom_color) {
    struct {
        box_draw_group group;
        box_draw_metadata metadata;
    } blob = {
        .group = {
            .type = make_type('G','L','H','0'),
            .metadata_offset = sizeof(box_draw_group),
        },
        .metadata = {0}, // zero out
    };

    box_draw_metadata *box = &blob.metadata;
    u16 border_index = get_border_index();
    box->border_index[0] = box->border_index[1] = box->border_index[2] = box->border_index[3] = border_index;
    box->border_unk[0] = 0x27; // unk const

    s16 border_offset = 0x80;
    box->inside_center_x = border_offset;
    box->inside_center_y = border_offset;
    box->center_x = center_x;
    box->center_y = center_y;

    box->width = width;
    box->height = height;
    box->inside_width = width - (border_offset << 1);
    box->inside_height = height - (border_offset << 1);

    copy_gx_color(top_color, &box->top_color[0]);
    copy_gx_color(top_color, &box->top_color[1]);
    copy_gx_color(bottom_color, &box->bottom_color[0]);
    copy_gx_color(bottom_color, &box->bottom_color[1]);

	int inside_x = box->center_x - (box->inside_width / 2);
	int inside_y = box->center_y - (box->inside_height / 2);

    GXColor box_color = {255, 255, 255, alpha};
	draw_box(0, &blob.group, &box_color, inside_x, inside_y, box->inside_width, box->inside_height);

    return;
}

#if 0
void patch_anim_draw() {
    prep_text_mode();

    GXColor top_color = {0x6e, 0x00, 0xb3, 0xc8};
    GXColor bottom_color = {0x80, 0x00, 0x57, 0xb4};
    draw_info_box(0x1200, 0x560, 0x1230, 0xb20, 0xff, &top_color, &bottom_color);
}
#endif

// --- Z button pill for the header ------------------------------------------
// The stock BIOS never shows a Z button, and its rounded-box renderer cannot
// shrink to pill size (the corner ring is bigger than the whole button, which
// is why the first attempt drew a bare rectangle). The pill is a prebaked
// texture instead: patches/data/zbtn_tex.bin, generated by tools/zbtn-texgen,
// rounded ends and the Z already in the pixels.
//
// The IPL draws textured quads with the pixels from a tex_data but the
// position and size from the blob ELEMENT record (BS2 fn 0x81309f3c: quad
// center = element base, quad dims = element w/h, both in the element table
// the draw_blob_* dispatchers walk). The record lives in RAM, so the icon
// slot's record is borrowed for one draw: patch position/size, draw, restore.
// The real icon draw later in the frame sees the original record again.
// Element space measured off two hardware shots: ~15.7 units/px in X, ~14.6
// in Y. Keep W:H at 2:1 -- the texture is 64x32, and any other quad aspect
// stretches the pill and the glyph. The pill ink covers 56x18 of the texture,
// so the visual button is ~0.875*W by ~0.56*H on screen (~44x14 px here).
#define ZBTN_POS_X 0x1b00 // element-space center of the pill -- tune on screen
#define ZBTN_POS_Y 0x0252
#define ZBTN_W     0x0316 // on-screen quad size; the 64x32 texture scales into it
#define ZBTN_H     0x016b

// blob_element and blob_find_element are in prompt.h -- the bottom prompt bar reaches its
// glyphs the same way.

static void draw_z_button(u8 ui_alpha) {
    blob_element *e = blob_find_element(menu_blob, make_type('i','c','0','0'));
    if (e == NULL) return;

    blob_element saved = *e;
    e->base_x = ZBTN_POS_X;
    e->base_y = ZBTN_POS_Y;
    e->width  = ZBTN_W;
    e->height = ZBTN_H;

    // Pulses off the IPL's own bar counter, which is what keeps it in step with the stock
    // B pill instead of running at a rate of its own (visibly slower before).
    GXColor tint = {0xFF, 0xFF, 0xFF, prompt_pulse_for_pill(ui_alpha)};

    setup_tex_draw(1, 0, 1);
    zbtn_texture.offset = (s32)((u32)&zbtn_tex_bin[0] - (u32)&zbtn_texture);
    draw_blob_tex(make_type('i','c','0','0'), menu_blob, &tint, &zbtn_texture);

    *e = saved;
}

// #define WITH_SPACE 1

void setup_icon_positions() {
    int base_x;
    switch (menu_grid_type) {
        case MENU_GRID_SQUARE_ICONS:
        default:
#if defined(WITH_SPACE) && WITH_SPACE
            base_x = -208;
#else
            base_x = -196;
#endif
            break;

        case MENU_GRID_BANNERS:
            base_x = -168;
            break;

        case MENU_GRID_SMALL_BANNERS:
            base_x = -189;
            break;
    }

    for (int col = 0; col < columns_per_line; col++) {
        position_t *pos = &icons_positions[col];
        pos->scale = 1.3;
        pos->opacity = 1.0;

        f32 pos_x = 0.0f;
        switch (menu_grid_type) {
            case MENU_GRID_SQUARE_ICONS:
            default:
                pos_x = base_x + (col * DRAW_OFFSET_X_SQUARE_ICONS);
#if defined(WITH_SPACE) && WITH_SPACE
                if (col >= 4) pos_x += 24; // card spacing
#endif
                break;

            case MENU_GRID_BANNERS:
                pos_x = base_x + (col * DRAW_OFFSET_X_BANNERS);
                break;

            case MENU_GRID_SMALL_BANNERS:
                pos_x = base_x + (col * DRAW_OFFSET_X_SMALL_BANNERS);
                break;
        }

        C_MTXIdentity(pos->m);
        pos->m[0][3] = pos_x;
        pos->m[1][3] = 0.0;
        pos->m[2][3] = 1.0;
    }
}

__attribute_used__ void update_icon_positions() {
    // Extruded cubes are about 3x wider, so reduce the rotation accordingly
    f32 rot_y_multiplier = using_extruded_cubes() ? 1000.0f / 3.0f : 1000.0f;

    f32 mult = 0.7; // 1.0 is more accurate
    selected_icon_mod.rot_diff_x = fast_cos(anim_step * 70) * 350 * mult;
    selected_icon_mod.rot_diff_y = fast_cos(anim_step * 35 - 15000) * rot_y_multiplier * mult;
    selected_icon_mod.rot_diff_z = fast_cos(anim_step * 35) * 1000 * mult;

    selected_icon_mod.move_diff_y = fast_sin(35 * anim_step - 0x4000) * 10.0 * mult;
    selected_icon_mod.move_diff_z = fast_sin(70 * anim_step) * 5.0 * mult;

    anim_step += 0x7; // why is this the const?
}


__attribute_data__ Mtx global_gameselect_matrix;
__attribute_data__ Mtx global_gameselect_inverse;
void set_gameselect_view(Mtx matrix, Mtx inverse) {
    C_MTXCopy(matrix, global_gameselect_matrix);
    C_MTXCopy(inverse, global_gameselect_inverse);
}

void fix_gameselect_view() {
    GX_LoadPosMtxImm(global_gameselect_matrix,0);
    GX_LoadNrmMtxImm(global_gameselect_inverse,0);
    GXSetCurrentMtx(0);
}

// Indexed by emu_sd_device, whose order is the device_prio[] loader-to-patches
// contract in emu/flippy_emu.c: { gcldr, sdc, sdb, sda, fldrv }.
static const char *device_header_names[] = {
    "ODE SD",    // gcldr
    "SD2SP2",    // sdc
    "SLOT B SD", // sdb
    "SLOT A SD", // sda
    "FLIPPY SD", // fldrv
};

static const char *device_header_text(void) {
    extern int emu_sd_device;
    if (emu_sd_device >= 0 && emu_sd_device < (int)(sizeof(device_header_names) / sizeof(device_header_names[0])))
        return device_header_names[emu_sd_device];
    return "CUBIBOOT New UI";
}

// --- info box text scrolling ---------------------------------------------
// The IPL blob text elements clip at the box edge. Both menus redraw every
// frame with a fresh string pointer, so scrolling is drawing from an offset:
// the title marquees on its own, the description pages with the L/R triggers.
// The two rows are not the same width: the description row starts after the
// ISO/DOL tag, so it fits a few glyphs fewer than the title row above it.
#define SCROLL_VISIBLE_TITLE 28 // glyphs that fit the browser's title row
#define SCROLL_VISIBLE_START 35 // the Game Play screen's title row fits 35 (hardware-measured)
#define SCROLL_VISIBLE_INFO  24 // glyphs that fit the narrower description row
#define SCROLL_LOOP_GAP      "    " // between the tail and the re-entering head
#define SCROLL_REPEAT_DELAY_FRAMES 20 // hold L/R this long before it auto-repeats
#define SCROLL_REPEAT_STEP_FRAMES   4 // then one character per this many frames
// L/R also react to the analog trigger travel, so pads whose triggers never
// reach the digital click (or lack it entirely) can scroll. Hysteresis keeps a
// worn trigger resting above zero from flapping.
#define TRIGGER_ANALOG_PRESS   0x40
#define TRIGGER_ANALOG_RELEASE 0x28

// Patched in by the loader (cubeboot/main.c) from config.ini's text_scroll and
// big_titles_scroll_speed keys. The delay is in seconds -- frames depend on the
// video mode, so it converts here. The marquee pace is frames per character
// step (1 = fastest); the loader clamps it to 1..255.
__attribute_data__ u32 text_scroll_enabled = 1;
__attribute_data__ u32 text_scroll_delay_s = 2;
__attribute_data__ u32 title_scroll_step_frames = 10;

static u16 scroll_start_hold_frames(void) {
    u32 fps = (rmode->viTVMode >> 2 == VI_NTSC) ? 60 : 50;
    u32 frames = text_scroll_delay_s * fps;
    if (frames > 60000) frames = 60000; // loader clamps at 600s; belt and braces for the u16 timers
    return (u16)frames;
}

static int title_scroll_off = 0;
static u16 title_scroll_timer = 0;
static int info_scroll_off = 0;
static int start_title_off = 0; // Game Play screen title, own element geometry
static u16 start_title_timer = 0;

// JPN banners are Shift-JIS: a lead byte must never be split from its trail
// byte or the IPL font renders garbage from the offset onward.
static bool scroll_sjis_lead(u8 c) {
    return (c >= 0x81 && c <= 0x9F) || (c >= 0xE0 && c <= 0xFC);
}

static int scroll_next(const char *s, int off, bool sjis) {
    if (s[off] == '\0') return off;
    if (sjis && scroll_sjis_lead((u8)s[off]) && s[off + 1] != '\0') return off + 2;
    return off + 1;
}

// Byte position after skipping nchars characters, never splitting an SJIS pair.
static int scroll_skip_chars(const char *s, int len, int nchars, bool sjis) {
    int off = 0;
    while (nchars-- > 0 && off < len) {
        if (sjis && scroll_sjis_lead((u8)s[off]) && off + 1 < len) off += 2;
        else off++;
    }
    return off;
}

// The description is one BNR field, but banners embed '\n' to stack extra rows
// (version, author, year). The grid's info element renders exactly one row of a
// multi-line string, so the grid always draws the rows joined into one stream
// (a single space replaces each break -- banner rows don't end in spaces, so
// nothing at all would glue words together) and the L/R offset walks the whole
// thing: every byte of every row passes through the box. The Game Play screen
// keeps the raw string; its draw_blob_text_long wraps all rows readably.
// Bounded by BNR_DESC_LEN, not strlen: a banner that fills the field to the
// brim carries no terminating NUL.
static const char *scroll_desc_flatten(const char *s) {
    static char flat[BNR_DESC_LEN * 2];
    int w = 0;
    bool sep_pending = false;
    for (int i = 0; i < BNR_DESC_LEN && s[i] != '\0'; i++) {
        if (s[i] == '\n' || s[i] == '\r') {
            if (w > 0) sep_pending = true; // runs of breaks collapse into one separator
            continue;
        }
        if (sep_pending) {
            if (flat[w - 1] != ' ') flat[w++] = ' ';
            sep_pending = false;
        }
        flat[w++] = s[i];
    }
    flat[w] = '\0';
    return flat;
}

// True while the flattened text still has content clipped past the box at this
// scroll position -- the R trigger's limit.
static bool scroll_desc_overflows(const char *s, int off_chars, bool sjis) {
    const char *flat = scroll_desc_flatten(s);
    int skip = scroll_skip_chars(flat, (int)strlen(flat), off_chars, sjis);
    return (int)strlen(flat + skip) > SCROLL_VISIBLE_INFO;
}

// Both menu draw paths fetch the entry each frame; the first one to see a new
// entry resets every scroll state so no offset outlives the string it indexed.
static void scroll_check_entry(gm_file_entry_t *entry) {
    static gm_file_entry_t *scroll_entry = NULL;
    if (entry == scroll_entry) return;
    scroll_entry = entry;
    title_scroll_off = info_scroll_off = start_title_off = 0;
    title_scroll_timer = start_title_timer = 0;
}

// Ticker-style marquee: the text runs left, a gap follows the tail, and the
// head re-enters right behind it; the loop parks only once the head is back at
// the box start. The resting frame is always the readable beginning -- a
// clipped tail is never the stop position, so the visible-width guess only
// decides WHETHER a title scrolls, never where it stops. Returns the string to
// draw this frame. The loop buffer is shared by both title elements and
// rebuilt on every call, which is fine: the IPL draw consumes it synchronously.
static const char *marquee_tick(const char *s, bool sjis, int visible, int *off, u16 *timer) {
    static char loop[BNR_FULL_TEXT_LEN * 2 + sizeof(SCROLL_LOOP_GAP)];
    const int gap = (int)sizeof(SCROLL_LOOP_GAP) - 1;

    int len = (int)strlen(s);
    if (len > BNR_FULL_TEXT_LEN) len = BNR_FULL_TEXT_LEN; // field may lack a NUL
    if (!text_scroll_enabled || len <= visible) {
        *off = 0;
        *timer = 0;
        return s;
    }

    int cycle = len + gap; // one full revolution: title + gap, then home again
    if (*off >= cycle) { // selection changed under a live offset
        *off = 0;
        *timer = 0;
    }
    if (*off == 0 && *timer < scroll_start_hold_frames()) {
        ++*timer;
        return s;
    }

    memcpy(loop, s, len);
    memcpy(loop + len, SCROLL_LOOP_GAP, gap);
    memcpy(loop + len + gap, s, len);
    loop[cycle + len] = '\0';

    if (*off == 0 || ++*timer >= title_scroll_step_frames) {
        *timer = 0;
        *off = scroll_next(loop, *off, sjis);
        if (*off >= cycle) {
            *off = 0; // head is home: park and hold before the next revolution
            return s;
        }
    }
    return *off ? loop + *off : s;
}

__attribute_data__ u32 current_gameselect_state = SUBMENU_GAMESELECT_LOADER;
// While this is set, the IPL owns the Game Play screen and its asynchronous disc state
// machine. The assembly draw dispatcher uses the same flag to restore the stock portion
// of the renderer which Cubiboot normally skips for its custom browser.
__attribute_data__ u32 stock_disc_mode = 0;
__attribute_used__ void custom_gameselect_menu(u8 broken_alpha_0, u8 alpha_1, u8 broken_alpha_2) {
    // color
    u8 ui_alpha = alpha_1;
    // u8 ui_alpha = alpha_2; // correct with animation
    GXColor white = {0xFF, 0xFF, 0xFF, ui_alpha};

    // text -- the header names the folder you are browsing. The card root has no folder
    // name to show, so it names the device the games come from instead.
    char header[48];
    const char *header_text = device_header_text();
    int path_len = (int)strlen(game_enum_path);
    if (path_len > 0 && game_enum_path[path_len - 1] == '/')
        path_len--; // the scan path carries a trailing slash

    if (path_len > 0) {
        int start = path_len;
        while (start > 0 && game_enum_path[start - 1] != '/')
            start--;

        int name_len = path_len - start;
        if (name_len > 0 && name_len < (int)sizeof(header)) {
            memcpy(header, &game_enum_path[start], name_len);
            header[name_len] = '\0';
            header_text = header;
        }
    }

    draw_text((char*)header_text, 20, 20, 4, &white);
    draw_text("Load Disc", 20, 338, 4, &white);

    // icons
    for (int pass = 0; pass < 2; pass++) {
        for (int line_num = 0; line_num < number_of_lines; line_num++) {
            line_backing_t *line_backing = &browser_lines[line_num];

            if (line_backing->transparency > 0 && line_backing->raw_position_y >= 0 && line_backing->raw_position_y < SCREEN_BOUND_TOTAL_Y) {
                f32 real_position_y = SCREEN_BOUND_TOP - line_backing->raw_position_y;
                // OSReport("line %d: %f\n", line_num, real_position_y);
                for (int col = 0; col < columns_per_line; col++) {
                    int slot_num = (line_num * columns_per_line) + col;

                    // bool has_texture = (slot_num < game_backing_count);
                    bool selected = (slot_num == selected_slot);

                    if (selected && pass == 0) continue; // skip selected icon on first pass
                    if (!selected && pass == 1) continue; // skip unselected icons on second pass

                    position_t *pos = &icons_positions[col];
                    f32 saved_x = pos->m[0][3];

                    // modify
                    pos->opacity = line_backing->transparency;
                    if (selected) {
                        pos->scale = 2.0;

                        apply_save_rot(selected_icon_mod.rot_diff_x, selected_icon_mod.rot_diff_y, selected_icon_mod.rot_diff_z, pos->m);

                        pos->m[0][3] = saved_x + selected_icon_mod.move_diff_y;
                        pos->m[1][3] = real_position_y - selected_icon_mod.move_diff_z;
                        pos->m[2][3] = 2.0;
                    } else {
                        pos->scale = 1.3;
                        pos->m[1][3] = real_position_y;
                    }
                    draw_save_icon(pos, slot_num, alpha_1, selected);

                    C_MTXIdentity(pos->m);
                    pos->m[0][3] = saved_x; // reset x
                    pos->m[1][3] = 0.0; // reset y
                    pos->m[2][3] = 1.0; // reset z
                }
            }
        }
    }

    // arrows
    fix_gameselect_view();
    setup_tex_draw(1, 0, 0);
    if (top_line_num > 0) {
        draw_named_tex(make_type('a','r','a','u'), menu_blob, &white, 0x800 - 80, 0); // TODO: y pos anim
    }
    if (number_of_lines > DRAW_TOTAL_ROWS && top_line_num < (number_of_lines - DRAW_TOTAL_ROWS)) {
        draw_named_tex(make_type('a','r','a','d'), menu_blob, &white, 0x800 - 80, 0); // TODO: y pos anim
    }

    // The list is a selection screen, so it gets the analog stick and the A button beside
    // the B the stock bar already draws. Same texture phase as the arrows above.
    prompt_bar_draw_glyphs(ui_alpha);

    // box
    GXColor top_color, bottom_color;
    theme_get_box_colors(&top_color, &bottom_color);
    draw_info_box(0x20f0, 0x560, 0x1230, 0x1640, ui_alpha, &top_color, &bottom_color);
    // Drawn here, not with the header text: the rounded border is textured, so
    // the pill needs the same GX phase the info box renders in -- in the text
    // phase it comes out a bare rectangle.
    draw_z_button(ui_alpha);
    prompt_bar_draw_labels(ui_alpha); // "Selection" and "Confirm" for the glyphs above

    gm_file_entry_t *entry = gm_get_game_entry(selected_slot);
    if (entry != NULL && selected_slot < game_backing_count) {
        bool sjis = entry->extra.game_id[3] == 'J';
        if (sjis) switch_lang_jpn();
        else switch_lang_eng();

        // info
        scroll_check_entry(entry);
        const char *title_draw = marquee_tick(entry->desc.fullGameName, sjis, SCROLL_VISIBLE_TITLE, &title_scroll_off, &title_scroll_timer);
        draw_blob_text(make_type('t','i','t','l'), menu_blob, &white, (char*)title_draw, 0x1f);
        const char *flat = scroll_desc_flatten(entry->desc.description);
        char *desc_draw = (char*)flat + scroll_skip_chars(flat, (int)strlen(flat), info_scroll_off, sjis);
        draw_blob_text(make_type('i','n','f','o'), menu_blob, &white, desc_draw, 0x1f);

        switch_lang_eng();
        if (entry->type == GM_FILE_TYPE_PROGRAM || entry->type == GM_FILE_TYPE_DIRECTORY) {
            // game source
            switch_lang_eng();
            draw_blob_border(make_type('f','r','m','c'), menu_blob, &white);

            char *type_text = entry->type == GM_FILE_TYPE_DIRECTORY ? "DIR" : "DOL";
            draw_text(type_text, 20, 125, 540, &white);

            const uint8_t *default_icon = entry->type == GM_FILE_TYPE_DIRECTORY ? &dir_tex_bin[0] : &dol_tex_bin[0];
            if (entry->asset.icon.state == GM_LOAD_STATE_NONE) {
                // icon image
                setup_tex_draw(1, 0, 1);
                icon_texture.offset = (s32)((u32)default_icon - (u32)&icon_texture);
                draw_blob_tex(make_type('i','c','0','0'), menu_blob, &white, &icon_texture);
            } else if (entry->asset.icon.state == GM_LOAD_STATE_LOADED) {
                // icon image
                setup_tex_draw(1, 0, 1);
                // TODO: handle format changes for compressed icons
                icon_texture.offset = (s32)((u32)entry->asset.icon.buf->data - (u32)&icon_texture);
                draw_blob_tex(make_type('i','c','0','0'), menu_blob, &white, &icon_texture);
            }
        } else if (entry->type == GM_FILE_TYPE_GAME || entry->type == GM_FILE_TYPE_APP) {
            // game source
            switch_lang_eng();
            draw_blob_border(make_type('f','r','m','c'), menu_blob, &white);
            draw_text(entry->type == GM_FILE_TYPE_APP ? "APP" : "ISO", 20, 125, 540, &white);

            if (entry->asset.banner.state == GM_LOAD_STATE_LOADED) {
                // banner image
                setup_tex_draw(1, 0, 1);
                banner_texture.offset = (s32)((u32)(entry->asset.banner.buf->data) - (u32)&banner_texture);
                draw_blob_tex(make_type('b','a','n','a'), menu_blob, &white, &banner_texture);
            }
        }
        switch_lang_orig();
    }

    return;
}

__attribute_used__ void original_gameselect_menu(u8 broken_alpha_0, u8 alpha_1, u8 broken_alpha_2) {
    // menu alpha
    u8 ui_alpha = alpha_1;
    GXColor white = {0xFF, 0xFF, 0xFF, ui_alpha};

    gm_file_entry_t *entry = gm_get_game_entry(selected_slot);
    if (entry == NULL) return; // protect against transition during enum
    bool title_sjis = entry->extra.game_id[3] == 'J';
    if (title_sjis) switch_lang_jpn();
    else switch_lang_eng();

    bool can_boot = emu_can_boot(entry);
    if (!can_boot)
        emu_draw_boot_error(entry->type, alpha_1);

    // An app carries a banner exactly like a disc does, so it draws one here too.
    bool has_banner = entry->type == GM_FILE_TYPE_GAME || entry->type == GM_FILE_TYPE_APP;
    if (has_banner && entry->asset.banner.state == GM_LOAD_STATE_LOADED) {
        // game banner
        setup_tex_draw(1, 0, 1);
        banner_texture.offset = (s32)((u32)(entry->asset.banner.buf->data) - (u32)&banner_texture);
        draw_blob_tex(make_type('b','a','n','a'), game_blob_b, &white, &banner_texture);
    }

    // game info
    prep_text_mode();
    scroll_check_entry(entry);
    const char *start_title_draw = marquee_tick(entry->desc.fullGameName, title_sjis, SCROLL_VISIBLE_START, &start_title_off, &start_title_timer);
    draw_blob_text(make_type('t','i','t','l'), game_blob_b, &white, (char*)start_title_draw, 0x40);
    if (has_banner) {
        // Author and description come out of the banner, for a disc and an app alike.
        draw_blob_text(make_type('m','a','k','r'), game_blob_b, &white, entry->desc.fullCompany, 0x40);
        draw_blob_text_long(make_type('i','n','f','o'), game_blob_b, &white, entry->desc.description, 0x80);
    } else {
        draw_blob_text(make_type('m','a','k','r'), game_blob_b, &white, entry->desc.description, 0x40);
    }

    // press start anim
    if (can_boot) {
        theme_recolor_start_blocks(); // must be immediately before the draw, see theme.c
        draw_start_anim(ui_alpha); // TODO: fix alpha timing
    }

    // fix camera again
    setup_gameselect_menu(0, 0, 0);

    // start string ("Press START to begin!") -- stays white on purpose; the themable
    // PRESS START is the big block graphic drawn by draw_start_anim above.
    switch_lang_orig();
    if (can_boot)
        draw_blob_fixed(game_blob_text, game_blob_a, game_blob_b, &white);

    return;
}

static bool first_transition = true;
static bool in_submenu_transition = false;
static u8 custom_menu_transition_alpha = 0xFF;
static u8 original_menu_transition_alpha = 0;
__attribute_used__ void pre_menu_alpha_setup() {
    menu_alpha_setup(); // run original function

    if (*cur_menu_id == MENU_GAMESELECT_ID && *prev_menu_id == MENU_GAMESELECT_TRANSITION_ID) {
        OSReport("Resetting back to SUBMENU_GAMESELECT_LOADER\n");
        current_gameselect_state = SUBMENU_GAMESELECT_LOADER;

        if (first_transition) {
            Jac_PlaySe(SOUND_MENU_ENTER);
            first_transition = false;
        }
    }
}

__attribute_used__ void mod_gameselect_draw(u8 alpha_0, u8 alpha_1, u8 alpha_2) {
    if (stock_disc_mode) {
        setup_gameselect_menu(alpha_0, alpha_1, alpha_2);
        return;
    }

    // this is for the camera
    setup_gameselect_menu(0, 0, 0);
    draw_grid(global_gameselect_matrix, alpha_1);

    // TODO: use GXColor instead of alpha byte
    u8 custom_alpha_1 = custom_menu_transition_alpha;
    u8 original_alpha_1 = original_menu_transition_alpha;

    if (alpha_1 != 0xFF) {
        custom_alpha_1 = alpha_1;
    }

    if (custom_alpha_1 != 0) custom_gameselect_menu(alpha_0, custom_alpha_1, alpha_2);
    if (original_alpha_1 != 0) original_gameselect_menu(0, original_alpha_1, 0); // fix alpha_0 + alpha_2?

    return;
}

__attribute_used__ s32 handle_gameselect_inputs() {
    extern u32 start_passthrough_game;

    // B leaves the stock Game Play screen without handing control back to the IPL's
    // top-level menu. Its normal input routine returns menu id 1 here, which is useful
    // to the unmodified menu but would move Cubiboot through the wrong transition.
    if (stock_disc_mode) {
        // START boots the disc through the passthrough path the loader has always used for
        // physical discs -- the same one 1.9.0 reaches from this button, which reads
        // out-of-region discs because nothing on it consults the console's region.
        if (pad_status->buttons_down & PAD_BUTTON_START) {
            // Only a disc that has actually been read boots, which is what the stock screen
            // does too -- START is live on the banner and inert on the other two states:
            //
            // - "Reading disc...": booting reads swiss-gc.dol through the file layer next,
            //   and on a FlippyDrive the banner read is holding the drive in bypass, where
            //   that layer is unreachable. Let the read finish first -- same reason B waits
            //   below.
            // - "Please insert a NINTENDO GAMECUBE DISC": there is nothing to boot. The
            //   passthrough would hand Swiss a drive with no readable disc in it.
            if (stock_disc_state != STOCK_DVD_STATE_READY) return MENU_GAMESELECT_ID;

            Jac_StopSoundAll();
            Jac_PlaySe(SOUND_MENU_FINAL);
            pad_motor_pulse();
            start_passthrough_game = 1;
            *bs2start_ready = 1;
            return MENU_GAMESELECT_ID;
        }

        if (pad_status->buttons_down & PAD_BUTTON_B) {
            // B always leaves. Refusing while a read was in flight -- to avoid abandoning
            // the drive in bypass mid-transfer -- meant B was dead for the whole of a read,
            // which is up to 15s, and dead outright whenever a read kept being restarted.
            // disc_banner_cancel() gives the drive back properly instead, and the
            // enumeration thread has to be started again here: it was stopped for the read,
            // and the read never got far enough to restart it itself.
            if (stock_disc_reading) {
                disc_banner_cancel();
                stock_disc_reading = false;
                stock_disc_state = STOCK_DVD_STATE_NO_DISC;
                gm_start_thread(game_enum_path[0] ? game_enum_path : NULL);
            }

            stock_disc_lid_opened = false;
            stock_disc_lid_frames = 0;
            stock_banner_cached_ready = *banner_ready;
            stock_disc_mode = 0;
            start_passthrough_game = 0;
            *banner_pointer = (u32)&default_opening_bin[0];
            *banner_ready = 1;
            stock_gameselect_init(0);

            // Nothing was loaded over the browser's memory on this path, so the grid it
            // had is still valid -- the rescan happens back on the Z press, while the disc
            // read owns the device layer.
            return MENU_GAMESELECT_TRANSITION_ID;
        }

        return stock_gameselect_input();
    }

    // Reading the cover register does not issue a drive command or stall the frame. Keep
    // sampling it while the browser is visible so a disc swap cannot reuse the preceding
    // disc's banner when the user returns to Game Play.
    if (dvd_cover_status()) {
        stock_banner_cached_ready = 0;
        stock_disc_lid_opened = true;
    }

    update_icon_positions();
    grid_update_icon_positions();

    // Last-played: select the saved game once the enum thread has finished scanning the
    // folder shown at cold boot. No-op on every later frame (pending slot is cleared).
    gm_apply_pending_last_played();

    // TODO: this code is so annoying haha... I should add a direction var
    // TODO: only works with numbers that do not divide into 255 (switch to floats?)
    u8 transition_step = 14;
    if (rmode->viTVMode >> 2 != VI_NTSC) transition_step = 16;
    if (in_submenu_transition) {
        if (custom_menu_transition_alpha != 0 && original_menu_transition_alpha != 0) {
            if ((255 - custom_menu_transition_alpha) < transition_step || (255 - original_menu_transition_alpha) < transition_step) {
                in_submenu_transition = false;

                custom_menu_transition_alpha = custom_menu_transition_alpha < 127 ? 0 : 255;
                original_menu_transition_alpha = original_menu_transition_alpha < 127 ? 0 : 255;
            }
        }
    }

    if (in_submenu_transition) {
        switch(current_gameselect_state) {
            case SUBMENU_GAMESELECT_LOADER:
                custom_menu_transition_alpha += transition_step;
                original_menu_transition_alpha -= transition_step;
                break;
            case SUBMENU_GAMESELECT_START:
                custom_menu_transition_alpha -= transition_step;
                original_menu_transition_alpha += transition_step;
                break;
            default:
        }
    }

    // L/R scroll the info box description a character at a time; holding a
    // trigger auto-repeats after a short delay. Bounded at both ends: L never
    // past the start, R never past the point where the flattened text fits the
    // row. The offset is a character count over the flattened stream (see
    // scroll_desc_flatten), which is what makes stepping back a plain
    // decrement even in SJIS.
    {
        static u16 lr_hold_timer = 0;
        static u8 lr_prev = 0; // bit0 = L active, bit1 = R active, last frame

        // A trigger counts as pressed on the digital click OR on enough analog
        // travel -- pads without the click (or that never reach it) still work.
        // The release threshold sits below the press one so a trigger resting
        // mid-travel cannot flap between frames. Edge detection is ours: the
        // IPL's buttons_down only knows the digital bits.
        u8 l_active = (pad_status->pad.button & PAD_TRIGGER_L) ||
                      pad_status->pad.triggerL >= ((lr_prev & 1) ? TRIGGER_ANALOG_RELEASE : TRIGGER_ANALOG_PRESS);
        u8 r_active = (pad_status->pad.button & PAD_TRIGGER_R) ||
                      pad_status->pad.triggerR >= ((lr_prev & 2) ? TRIGGER_ANALOG_RELEASE : TRIGGER_ANALOG_PRESS);
        u8 lr_now = (l_active ? 1 : 0) | (r_active ? 2 : 0);
        u8 lr_fresh = lr_now & ~lr_prev;
        lr_prev = lr_now;

        if (lr_now == 0) {
            lr_hold_timer = 0;
        } else if (current_gameselect_state == SUBMENU_GAMESELECT_LOADER && !in_submenu_transition) {
            bool step;
            if (lr_fresh) {
                lr_hold_timer = 0; // fresh press: step now, repeat after the delay
                step = true;
            } else {
                lr_hold_timer++;
                step = lr_hold_timer >= SCROLL_REPEAT_DELAY_FRAMES &&
                       (lr_hold_timer - SCROLL_REPEAT_DELAY_FRAMES) % SCROLL_REPEAT_STEP_FRAMES == 0;
            }

            gm_file_entry_t *scroll_target = gm_get_game_entry(selected_slot);
            if (step && scroll_target != NULL && selected_slot < game_backing_count) {
                bool sjis = scroll_target->extra.game_id[3] == 'J';
                if (r_active) {
                    if (scroll_desc_overflows(scroll_target->desc.description, info_scroll_off, sjis))
                        info_scroll_off++;
                } else if (info_scroll_off > 0) {
                    info_scroll_off--;
                }
            }
        }
    }

    if (pad_status->buttons_down & PAD_TRIGGER_Z) {
        // Switch to the disc screen on this frame and read the disc underneath it. The read
        // is stepped a frame at a time (see disc_banner_poll), so the spin-up of an idle
        // drive plays out under the stock "Reading disc..." animation instead of freezing
        // the menu on the button press.
        //
        // An ODE occupies the drive connector, so there is no disc for this screen to read,
        // and taking it into bypass would point the file layer -- which is how the game
        // list is being read on a GC Loader -- at raw sectors mid-session.
        //
        // A FlippyDrive is not refused: it rides the drive ribbon beside the optical
        // drive instead of replacing it, and bypass makes it transparent so that drive
        // answers -- dvd_custom_bypass_enter() sends its bypass command when the flippy
        // is the active device. A flippy console whose drive was removed just plays out
        // the stock no-disc screen after the read times out.
        //
        // Only a positive identification refuses. DRIVE_ID_NONE has to open the screen:
        // it means the drive did not answer the inquiry, which an optical drive that has
        // not been reset does routinely, so treating it as "no drive" would take the disc
        // screen away from the consoles it is for. drive_probe() is cached from startup,
        // so this asks nothing of the bus.
        if (drive_probe() == DRIVE_ID_GCODE) {
            Jac_PlaySe(SOUND_CARD_ERROR);
            return MENU_GAMESELECT_TRANSITION_ID;
        }

        // The enumeration thread stands down for the duration: it and the disc read would
        // be driving the same device layer at once, and bypass points that layer at the
        // drive rather than the card.
        gm_deinit_thread();
        disc_banner_start(&disc_banner);

        *banner_ready = 0;
        stock_disc_state = STOCK_DVD_STATE_READING;
        stock_disc_reading = true;
        stock_disc_lid_opened = false;
        stock_gameselect_init(0);
        stock_disc_mode = 1;

        // add test code here
        /*load_stub(); // exit to loader again
        u32 *sig = (u32*)0x80001804;
        if ((*sig++ == 0x53545542 || *sig++ == 0x53545542) && *sig == 0x48415858) {
            static void (*reload)(void) = (void(*)(void))0x80001800;
            run(reload);
        }*/
    }

    if (pad_status->buttons_down & PAD_BUTTON_B) {
        if (current_gameselect_state == SUBMENU_GAMESELECT_START && !in_submenu_transition) {
            in_submenu_transition = true;
            current_gameselect_state = SUBMENU_GAMESELECT_LOADER;
            Jac_PlaySe(SOUND_SUBMENU_EXIT);
        } else if (!in_submenu_transition) {
            // TODO: check current path depth
            if (strcmp(game_enum_path, "/") != 0) {
                gm_deinit_thread();
                Jac_PlaySe(SOUND_MENU_EXIT);
                gm_start_thread("..");
            } else {
                anim_step = 0; // anim reset
                *banner_pointer = (u32)&default_opening_bin[0]; // banner reset
                Jac_PlaySe(SOUND_MENU_EXIT);
                return MENU_GAMESELECT_ID;
            }
        }
    }

    if (pad_status->buttons_down & PAD_BUTTON_A && current_gameselect_state == SUBMENU_GAMESELECT_LOADER) {
        if (selected_slot < game_backing_count && !in_submenu_transition) {
            gm_file_entry_t *entry = gm_get_game_entry(selected_slot);
            if (entry->type == GM_FILE_TYPE_DIRECTORY) {
                OSReport("Selected DIR slot: %d (%p)\n", selected_slot, entry);

                gm_deinit_thread();
                Jac_PlaySe(SOUND_SUBMENU_ENTER);

                char path[128];
                sprintf(path, "%s/", entry->path);
                gm_start_thread(path);
            } else {
                in_submenu_transition = true;
                current_gameselect_state = SUBMENU_GAMESELECT_START;

                Jac_PlaySe(SOUND_SUBMENU_ENTER);
                setup_gameselect_anim();
                setup_cube_anim();

                if (entry->type == GM_FILE_TYPE_GAME) {
                    mcp_set_gameid(entry);
                }

                // OSReport("Selected slot: %d (%p)\n", selected_slot, asset);
            }
        }
    }

    // if (pad_status->buttons_down & PAD_BUTTON_START && current_gameselect_state == SUBMENU_GAMESELECT_LOADER) {
    //     ...
    // }

    if (pad_status->buttons_down & PAD_BUTTON_START && current_gameselect_state == SUBMENU_GAMESELECT_START) {
        Jac_StopSoundAll();
        Jac_PlaySe(SOUND_MENU_FINAL);
        gm_file_entry_t *entry = gm_get_game_entry(selected_slot);

        if (!emu_can_boot(entry))
            return MENU_GAMESELECT_TRANSITION_ID;

        // Only once the boot is certain, so a refused entry stays silent.
        pad_motor_pulse();

        // No save step needed: cubeboot boots games via swiss-gc.dol autoload, so Swiss
        // records this launch in its own recent list, which we read back at the next cold
        // boot to pre-select (see gm_read_last_played).

        memcpy(&boot_entry, entry, sizeof(gm_file_entry_t));
        if (boot_entry.second != NULL) {
            memcpy(&second_boot_entry, boot_entry.second, sizeof(gm_file_entry_t));
            boot_entry.second = &second_boot_entry;
        }
        *bs2start_ready = 1;
    }

    if (current_gameselect_state == SUBMENU_GAMESELECT_LOADER) {
        if (pad_status->analog_down & ANALOG_RIGHT) {
            if ((selected_slot % columns_per_line) == (columns_per_line - 1)) {
                Jac_PlaySe(SOUND_CARD_ERROR);
            }
            else {
                Jac_PlaySe(SOUND_CARD_MOVE);
                selected_slot++;
            }
        }

        if (pad_status->analog_down & ANALOG_LEFT) {
            if ((selected_slot % columns_per_line) == 0) {
                Jac_PlaySe(SOUND_CARD_ERROR);
            }
            else {
                Jac_PlaySe(SOUND_CARD_MOVE);
                selected_slot--;
            }
        }

        if (pad_status->analog_down & ANALOG_DOWN) {
            if (number_of_lines - top_line_num == 4 && (selected_slot + columns_per_line) > (number_of_lines * columns_per_line - 1)) {
                // OSReport("SKIP MOVE DOWN: top_line_num = %d\n", top_line_num);
                Jac_PlaySe(SOUND_CARD_ERROR);
            } else {
                Jac_PlaySe(SOUND_CARD_MOVE);
                line_backing_t *line_backing = &browser_lines[selected_slot / columns_per_line];
                if (get_position_after(line_backing) >= DRAW_BOUND_BOTTOM - DRAW_OFFSET_Y - 10) {
                    if (gm_can_move() && grid_dispatch_navigate_down() == GRID_MOVE_SUCCESS) {
                        gm_line_changed(1);
                        selected_slot += columns_per_line;
                        top_line_num++;
                    }
                } else {
                    selected_slot += columns_per_line;
                }
            }
        }

        if (pad_status->analog_down & ANALOG_UP) {
            if (top_line_num == 0 && (selected_slot - columns_per_line) < 0) {
                // OSReport("SKIP MOVE UP: top_line_num = %d\n", top_line_num);
                Jac_PlaySe(SOUND_CARD_ERROR);
            } else {
                Jac_PlaySe(SOUND_CARD_MOVE);
                line_backing_t *line_backing = &browser_lines[selected_slot / columns_per_line];
                if (top_line_num != 0 && get_position_after(line_backing) <= DRAW_BOUND_TOP + DRAW_OFFSET_Y - 10) {
                    if (gm_can_move() && grid_dispatch_navigate_up() == GRID_MOVE_SUCCESS) {
                        gm_line_changed(-1);
                        selected_slot -= columns_per_line;
                        top_line_num--;
                    }
                } else {
                    selected_slot -= columns_per_line;
                }
            }
            
            // OSReport("top_line_num = %d\n", top_line_num);
            // OSReport("selected_slot = %d\n", selected_slot);
        }
    }

    return MENU_GAMESELECT_TRANSITION_ID;
}

// The build id stays in the binary so a dump can still be identified
// (`strings | grep`), even with the on-screen watermark gone. In .data because
// the patch link script drops unreferenced rodata sections.
__attribute_data__ char build_version_str[] = "cubiboot " CUBIBOOT_VERSION;

__attribute_data__ u8 show_watermark = 1;
void alpha_watermark(void) {
    // Removed by request: the yellow overlay sat on the header row and got in
    // the way of the Load Disc button and text. The hook and the
    // show_watermark config plumbing stay, so an opt-in stamp can return
    // later; the version is still shown by the banner intro (brand_opening).

    // What the hook is still good for: the IPL calls it once per menu frame with no
    // condition attached, which makes it the place to time the START rumble. The input hook
    // cannot do it -- once a boot is pending the IPL runs its fade-out instead of calling
    // that -- and the game-select draw is skipped whenever that screen's alpha is zero.
    pad_motor_tick();
}
