/* Rain on NBG2 (D-RAIN-5). See sat_rain.h. */

#include "sat_rain.h"

#include <yaul.h>

#include <stdbool.h>

#include "graphics/vrx_rain.h"
#include "math/fx_trig.h"
#include "world/vrx_weather.h"

/* The half of bank 0 behind the HUD's bitmap. A tile set for a lean of 0, 1
 * and 2: the sheet of VRX_RAIN_W x VRX_RAIN_H pixels in characters of 16x16,
 * 16 colours. A lean to the left is the same set mirrored. Then a page for
 * every lean, which repeats the sheet over 512x512 pixels. */
#define TILES       VDP2_VRAM_ADDR(0, 0x10000)
#define SET_BYTES   (VRX_RAIN_W * VRX_RAIN_H / 2)
#define SETS        (VRX_RAIN_LEANS + 1)
#define PAGES       (TILES + SETS * SET_BYTES) /* 0x1C000 */
#define PAGE_BYTES  0x800u
#define PAGE(lean)  (PAGES + (uint32_t)((lean) + VRX_RAIN_LEANS) * PAGE_BYTES)
#define COLUMNS     (VRX_RAIN_W / 16)
#define ROWS        (VRX_RAIN_H / 16)
#define CHAR_BYTES  128u
#define PAGE_CHARS  32

/* Colours 16..31: beside the HUD's, before the sky's. */
#define PALETTE     VDP2_CRAM_ADDR(16)
#define PALETTE_NUMBER 1u

/* Reads of bank 0: the HUD's bitmap, then NBG2's names and characters. */
#define READS       0x426EEEEEu
#define READS_HUD   0x4EEEEEEEu

/* Colour calculation: NBG2 is added to what is under it as it is. */
#define CC_ADD_NBG2 0x0104u
#define CC_NONE     0x0000u

static const vdp2_scrn_cell_format_t g_format = {
    .scroll_screen = VDP2_SCRN_NBG2,
    .ccc = VDP2_SCRN_CCC_PALETTE_16,
    .char_size = VDP2_SCRN_CHAR_SIZE_2X2,
    .pnd_size = 1,
    .aux_mode = VDP2_SCRN_AUX_MODE_0,
    .plane_size = VDP2_SCRN_PLANE_SIZE_1X1,
    .cpd_base = TILES,
    .palette_base = PALETTE
};

/* What the grey light falls on: everything but the HUD and the text. */
static const vdp2_scrn_t g_lit[] = { VDP2_SCRN_SPRITE, VDP2_SCRN_BACK,
                                     VDP2_SCRN_NBG1, VDP2_SCRN_NBG2 };

static vrx_rain g_rain;
static bool g_built, g_on;
static int g_weather;
static uint16_t g_colors[VRX_RAIN_GROUPS];
static volatile bool g_colors_new;

static void pixel(int set, int x, int y, unsigned color)
{
    /* Characters one after the other, each four cells of 8x8: upper left,
     * upper right, lower left, lower right; eight pixels are two words. */
    uint32_t at;
    volatile uint16_t *word;
    unsigned shift = 12u - (unsigned)(x & 3) * 4u;

    x &= VRX_RAIN_W - 1;
    y &= VRX_RAIN_H - 1;
    at = (uint32_t)((y >> 4) * COLUMNS + (x >> 4)) * CHAR_BYTES +
         (uint32_t)(((y >> 3) & 1) * 2 + ((x >> 3) & 1)) * 32u +
         (uint32_t)(y & 7) * 4u + (uint32_t)((x >> 2) & 1) * 2u;
    word = (volatile uint16_t *)(TILES + (uint32_t)set * SET_BYTES + at);
    *word = (uint16_t)((*word & ~(15u << shift)) | color << shift);
}

/* Tiles and pages, once. */
static void build(void)
{
    static vrx_rain_streak streak[VRX_RAIN_STREAKS];
    volatile uint16_t *words = (volatile uint16_t *)TILES;
    int set, lean, i, k;

    for (i = 0; i < SETS * SET_BYTES / 2; i++) {
        words[i] = 0;
    }
    vrx_rain_streaks(streak);
    for (set = 0; set < SETS; set++) {
        for (i = 0; i < VRX_RAIN_STREAKS; i++) {
            for (k = 0; k < streak[i].length; k++) {
                pixel(set, streak[i].x + vrx_rain_shift(set, k),
                      streak[i].y + k, streak[i].group);
            }
        }
    }
    for (lean = -VRX_RAIN_LEANS; lean <= VRX_RAIN_LEANS; lean++) {
        volatile uint16_t *page = (volatile uint16_t *)PAGE(lean);
        int mirror = lean < 0;

        set = mirror ? -lean : lean;
        for (i = 0; i < PAGE_CHARS * PAGE_CHARS; i++) {
            int column = i % PAGE_CHARS % COLUMNS;
            int row = i / PAGE_CHARS % ROWS;
            uint32_t character = TILES + (uint32_t)set * SET_BYTES;

            column = mirror ? COLUMNS - 1 - column : column;
            character += (uint32_t)(row * COLUMNS + column) * CHAR_BYTES;
            page[i] = (uint16_t)(PALETTE_NUMBER << 12 |
                                 (unsigned)mirror << 10 |
                                 ((character >> 7) & 0x3FFu));
        }
    }
    g_built = true;
}

static void page_set(int lean)
{
    int plane;

    for (plane = 0; plane < 4; plane++) {
        vdp2_scrn_map_plane_set(&g_format, (vdp2_scrn_plane_t)plane,
                                PAGE(lean));
    }
}

static void colors_next(void)
{
    int i;

    g_colors_new = false;
    for (i = 0; i < VRX_RAIN_GROUPS; i++) {
        uint8_t c[3];

        vrx_rain_color(&g_rain, g_weather, i + 1, c);
        g_colors[i] = RGB1555(1, c[0] >> 3, c[1] >> 3, c[2] >> 3).raw;
    }
    g_colors_new = true;
}

void sat_rain_start(void)
{
    const vdp2_scrn_normal_map_t map = {
        .base_addr = { PAGE(0), PAGE(0), PAGE(0), PAGE(0) }
    };
    vdp2_scrn_coff_rgb_t offset;
    int16_t light[3];
    unsigned i;

    g_weather = vrx_weather_get();
    if (g_weather == VRX_WEATHER_DRY) {
        sat_rain_hide();
        return;
    }
    if (!g_built) {
        build();
    }
    vrx_rain_reset(&g_rain);
    colors_next();

    vdp2_vram_cycp_get()->pt[0].raw = READS;
    vdp2_scrn_cell_format_set(&g_format, &map);
    vdp2_scrn_priority_set(VDP2_SCRN_NBG2, 7); /* the HUD, NBG0, wins a tie */
    vdp2_regs_get()->ccctl = CC_ADD_NBG2;

    /* The offset goes with the topmost layer of a pixel, so the rain has it
     * too: where it adds nothing it must not show as a lighter pixel. */
    vrx_rain_light(g_weather, light);
    offset.r = light[0];
    offset.g = light[1];
    offset.b = light[2];
    vdp2_scrn_coff_rgb_set(VDP2_SCRN_COFF_A, &offset);
    for (i = 0; i < sizeof g_lit / sizeof g_lit[0]; i++) {
        vdp2_scrn_coff_set(g_lit[i], VDP2_SCRN_COFF_A);
    }
    vdp2_scrn_display_set(vdp2_scrn_display_get() | VDP2_SCRN_DISPTP_NBG2);
    g_on = true;
}

void sat_rain_view(const vrx_view *view, const fx32 velocity[3],
                   uint32_t ticks)
{
    if (!g_on) {
        return;
    }
    vrx_rain_update(&g_rain, ticks, fx_atan2(view->sin_yaw, view->cos_yaw),
                    vrx_rain_speed(velocity));
    page_set(g_rain.lean);
    /* The scroll is where the screen starts on the page. This layer cannot
     * be enlarged: in high-res the drops are half as long, and the steps
     * double to fall as fast. */
    vdp2_scrn_scroll_x_set(VDP2_SCRN_NBG2,
                           (fix16_t)((VRX_RAIN_W - g_rain.x)
                                     << vrx_quads_double) << 16);
    vdp2_scrn_scroll_y_set(VDP2_SCRN_NBG2,
                           (fix16_t)((VRX_RAIN_H - g_rain.y)
                                     << vrx_quads_double) << 16);
    colors_next();
}

void sat_rain_hide(void)
{
    unsigned i;

    g_on = false;
    g_colors_new = false;
    vdp2_scrn_display_set(vdp2_scrn_display_get() & ~VDP2_SCRN_DISPTP_NBG2);
    vdp2_regs_get()->ccctl = CC_NONE;
    for (i = 0; i < sizeof g_lit / sizeof g_lit[0]; i++) {
        vdp2_scrn_coff_unset(g_lit[i]);
    }
    vdp2_vram_cycp_get()->pt[0].raw = READS_HUD;
}

void sat_rain_blank(void)
{
    volatile uint16_t *cram = (volatile uint16_t *)PALETTE;
    int i;

    if (!g_colors_new) {
        return;
    }
    g_colors_new = false;
    for (i = 0; i < VRX_RAIN_GROUPS; i++) {
        cram[1 + i] = g_colors[i];
    }
}
