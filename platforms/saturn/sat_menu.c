/* Pre-race menus on the Saturn (D-MENU-3). See sat_menu.h. */

#include "sat_menu.h"

#include <yaul.h>

#include <stdlib.h>
#include <string.h>

#include "graphics/vrx_font.h"
#include "graphics/vrx_object_quads.h"
#include "graphics/vrx_palette.h"
#include "graphics/vrx_quads.h"
#include "sat_video.h"

/* The HUD's bitmap (sat_hud.c): bank 0, 512x256 pixels, 4 bits each. */
#define BITMAP       VDP2_VRAM_ADDR(0, 0)
#define BITMAP_WORDS 128 /* 16-bit words per row */

/* Palette entries of the text. 0 is transparent. */
enum { INK_TEXT = 1, INK_YELLOW, INK_DIM };

static uint32_t g_text_changes; /* menu->changes when the text was written */
static int g_text_valid;
static int16_t g_track[VRX_MENU_MAX_TRACK_POINTS][2];

static void text_clear(void)
{
    volatile uint32_t *vram = (volatile uint32_t *)BITMAP;
    int i;

    for (i = 0; i < 256 * BITMAP_WORDS / 2; i++) {
        vram[i] = 0;
    }
}

static void pixel(int x, int y, int ink)
{
    volatile uint16_t *word;
    int shift;

    if (x < 0 || y < 0 || x >= VRX_QUADS_WIDTH || y >= VRX_QUADS_HEIGHT) {
        return;
    }
    word = (volatile uint16_t *)BITMAP + y * BITMAP_WORDS + (x >> 2);
    shift = 12 - (x & 3) * 4;
    *word = (uint16_t)((*word & ~(15u << shift)) | (unsigned)ink << shift);
}

static void text(const vrx_menu_draw *d)
{
    int ink = d->color == VRX_COLOR_MENU_YELLOW ? INK_YELLOW
              : d->color == VRX_COLOR_MENU_DIM  ? INK_DIM
                                                : INK_TEXT;
    int x = d->x, s = d->scale < 1 ? 1 : d->scale;
    const char *c;

    for (c = d->text; *c != '\0'; c++, x += VRX_FONT_CELL_W * s) {
        const uint8_t *columns = vrx_font_glyph(*c);
        int col, row, i, j;

        for (col = 0; col < 5; col++) {
            for (row = 0; row < 7; row++) {
                if (!(columns[col] & (1u << row))) {
                    continue;
                }
                for (j = 0; j < s; j++) {
                    for (i = 0; i < s; i++) {
                        pixel(x + col * s + i, d->y + row * s + j, ink);
                    }
                }
            }
        }
    }
}

void sat_menu_init(void)
{
    static const vdp2_scrn_bitmap_format_t format = {
        .scroll_screen = VDP2_SCRN_NBG0,
        .ccc = VDP2_SCRN_CCC_PALETTE_16,
        .bitmap_size = VDP2_SCRN_BITMAP_SIZE_512X256,
        .palette_base = VDP2_CRAM_ADDR(0),
        .bitmap_base = BITMAP
    };
    static const uint8_t inks[] = { VRX_COLOR_MENU_TEXT,
                                    VRX_COLOR_MENU_YELLOW,
                                    VRX_COLOR_MENU_DIM };
    volatile uint16_t *cram = (volatile uint16_t *)VDP2_CRAM_ADDR(0);
    int i;

    cram[0] = 0;
    for (i = 0; i < (int)sizeof inks; i++) {
        const uint8_t *c = vrx_palette[inks[i]];

        cram[1 + i] = RGB1555(1, c[0] >> 3, c[1] >> 3, c[2] >> 3).raw;
    }
    text_clear();
    vdp2_vram_cycp_get()->pt[0].raw = 0x4EEEEEEE;
    vdp2_scrn_bitmap_format_set(&format);
    vdp2_scrn_priority_set(VDP2_SCRN_NBG0, 7);
    vdp2_scrn_scroll_x_set(VDP2_SCRN_NBG0, FIX16(0.0f));
    vdp2_scrn_scroll_y_set(VDP2_SCRN_NBG0, FIX16(0.0f));
    vdp2_scrn_display_set(vdp2_scrn_display_get() | VDP2_SCRN_DISPTP_NBG0);
    g_text_valid = 0;
}

void sat_menu_done(void)
{
    vdp2_scrn_display_set(vdp2_scrn_display_get() & ~VDP2_SCRN_DISPTP_NBG0);
    text_clear();
    g_text_valid = 0;
}


/* A screen quad straight into the list (no clipping needed). */
static void screen_quad(vrx_quad_list *list, int x0, int y0, int x1, int y1,
                        int x2, int y2, int x3, int y3, int color)
{
    vrx_quad *q;

    if (list->count >= list->capacity) {
        list->dropped++;
        return;
    }
    q = &list->quads[list->count++];
    q->v[0][0] = (int16_t)x0;
    q->v[0][1] = (int16_t)y0;
    q->v[1][0] = (int16_t)x1;
    q->v[1][1] = (int16_t)y1;
    q->v[2][0] = (int16_t)x2;
    q->v[2][1] = (int16_t)y2;
    q->v[3][0] = (int16_t)x3;
    q->v[3][1] = (int16_t)y3;
    q->color = VRX_COLOR_WORD(color, 0);
}

static void fill(vrx_quad_list *list, int x, int y, int w, int h, int color)
{
    if (w <= 0 || h <= 0) {
        return;
    }
    screen_quad(list, x, y, x + w - 1, y, x + w - 1, y + h - 1, x,
                y + h - 1, color);
}

static void car_view(vrx_quad_list *list, const vrx_menu_draw *d)
{
    static vrx_render_scene scene;
    vrx_car_spin spin = { { 0, 0, 0, 0 }, 0 };
    vrx_view view;
    int first = list->count, i, k;
    int dx = d->x + d->w / 2 - VRX_QUADS_CENTER_X;
    int dy = d->y + d->h / 2 - VRX_QUADS_CENTER_Y;

    vrx_menu_car_scene(&scene, d->id, d->yaw, VRX_QUADS_FOCAL, d->w);
    vrx_view_set(&view, &scene);
    spin.tick = scene.sim_tick;
    vrx_car_quads_add(list, &view, &scene, &spin);
    for (i = first; i < list->count; i++) {
        for (k = 0; k < 4; k++) {
            list->quads[i].v[k][0] = (int16_t)(list->quads[i].v[k][0] + dx);
            list->quads[i].v[k][1] = (int16_t)(list->quads[i].v[k][1] + dy);
        }
    }
}

static void track(vrx_quad_list *list, const vrx_menu_draw *d)
{
    int n = vrx_menu_track_line(d->id, d->x, d->y, d->w, d->h, g_track,
                                VRX_MENU_MAX_TRACK_POINTS);
    int t = d->thick < 1 ? 1 : d->thick;
    int i;

    for (i = 0; i + 1 < n; i++) {
        int x0 = g_track[i][0], y0 = g_track[i][1];
        int x1 = g_track[i + 1][0], y1 = g_track[i + 1][1];
        /* A band t pixels across the line's main direction. */
        int ox = abs(x1 - x0) >= abs(y1 - y0) ? 0 : t;
        int oy = ox == 0 ? t : 0;

        x0 -= ox / 2;
        x1 -= ox / 2;
        y0 -= oy / 2;
        y1 -= oy / 2;
        screen_quad(list, x0, y0, x1, y1, x1 + ox, y1 + oy, x0 + ox,
                    y0 + oy, d->color);
    }
}

int sat_menu_draw(vrx_menu *menu)
{
    static vrx_menu_draw items[VRX_MENU_MAX_DRAW];
    int n = vrx_menu_layout(menu, VRX_QUADS_WIDTH, VRX_QUADS_HEIGHT, items);

    return sat_menu_draw_items(items, n, menu->changes);
}

int sat_menu_draw_items(const vrx_menu_draw *items, int n, uint32_t changes)
{
    vrx_quad_list *list = sat_video_begin();
    int redo_text = !g_text_valid || changes != g_text_changes;
    int i;

    if (redo_text) {
        text_clear();
    }
    sat_video_horizon(VRX_QUADS_HEIGHT);
    for (i = 0; i < n; i++) {
        const vrx_menu_draw *d = &items[i];

        switch (d->kind) {
        case VRX_MENU_FILL:
            fill(list, d->x, d->y, d->w, d->h, d->color);
            break;
        case VRX_MENU_FRAME:
            fill(list, d->x, d->y, d->w, d->thick, d->color);
            fill(list, d->x, d->y + d->h - d->thick, d->w, d->thick,
                 d->color);
            fill(list, d->x, d->y, d->thick, d->h, d->color);
            fill(list, d->x + d->w - d->thick, d->y, d->thick, d->h,
                 d->color);
            break;
        case VRX_MENU_TEXT:
            if (redo_text) {
                text(d);
            }
            break;
        case VRX_MENU_CAR_VIEW:
            car_view(list, d);
            break;
        case VRX_MENU_TRACK:
            track(list, d);
            break;
        default:
            break;
        }
    }
    g_text_changes = changes;
    g_text_valid = 1;
    (void)sat_video_draw(NULL);
    return list->count;
}
