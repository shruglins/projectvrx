/* Race HUD on the VDP2 (S4-7, D-HUD-1, D-HUD-3). See sat_hud.h. */

#include "sat_hud.h"

#include <yaul.h>

#include <stdio.h>
#include <string.h>

#include "graphics/vrx_font.h"
#include "graphics/vrx_hud_panel.h"
#include "graphics/vrx_quads.h" /* screen size */
#include "sat_lwram.h"

/* Bank 0 holds the bitmap: 512x256 pixels, 4 bits each. */
#define BITMAP       VDP2_VRAM_ADDR(0, 0)
#define BITMAP_WORDS 128 /* 16-bit words per row */

/* Everything is laid out on 320 columns, centred on a wider screen, with a
 * margin for the television's overscan. All y are screen rows. */
#define OFFSET  ((VRX_QUADS_WIDTH - 320) / 2 / 4) /* words */
#define COLUMNS (320 / 4)                         /* words */
#define LEFT    8

/* Middle band: the countdown, GO and FINISHED with a dark shadow,
 * transparent around the letters. The PC puts them at 160 of 480 rows,
 * scale 10 (5 finished). Here a little larger than half and centred, so
 * with the chase camera they sit under the yellow start gantry, not on it
 * (D-HUD-1). */
#define MID_H   68 /* the pause menu; scale 6 and its shadow take 44 */
#define MID_Y   (VRX_QUADS_HEIGHT / 2 - MID_H / 2)

/* A copy of its rows in RAM, four pixels per word, so the VRAM is only
 * written, in 16-bit words. The bands of the HUD (vrx_hud_panel.h) are the
 * same. They change with the figures on them, a few at a time, so they can be
 * in the slow RAM. */
static VRX_SLOW_RAM uint16_t g_mid[MID_H][COLUMNS];

static char g_banner[16];
static int g_banner_x, g_banner_w; /* columns the middle text covers */
static int g_pause_shown; /* cursor of the pause menu shown, -1 = none */

#define PAUSE_W 120
#define PAUSE_X ((320 - PAUSE_W) / 2)

static void rect(int x, int y, int w, int h, int color)
{
    int py;

    for (py = y; py < y + h; py++) {
        vrx_hud_span(g_mid[py - MID_Y], x, x + w, color);
    }
}

static void copy_out(int x, int y, int w, int h)
{
    volatile uint16_t *vram = (volatile uint16_t *)BITMAP;
    int first = x >> 2, last = (x + w - 1) >> 2;
    int i, row;

    for (row = y; row < y + h; row++) {
        const uint16_t *words = g_mid[row - MID_Y];

        for (i = first; i <= last; i++) {
            vram[row * BITMAP_WORDS + OFFSET + i] = words[i];
        }
    }
}

/* One character; `back` fills its cell first, -1 leaves it as it is. */
static void glyph(int x, int y, int scale, int color, int back, char c)
{
    const uint8_t *columns = vrx_font_glyph(c);
    int col, row;

    if (back >= 0) {
        rect(x, y, VRX_FONT_CELL_W * scale, 7 * scale, back);
    }
    /* Each run of lit font pixels in a row is one rectangle. */
    for (row = 0; row < 7; row++) {
        for (col = 0; col < 5; col++) {
            int end = col;

            while (end < 5 && (columns[end] & (1u << row))) {
                end++;
            }
            if (end > col) {
                rect(x + col * scale, y + row * scale, (end - col) * scale,
                     scale, color);
                col = end;
            }
        }
    }
}

/* What changed in a band of the HUD, to the screen. */
static void band_out(int band, int word, int row, int words, int rows)
{
    int y = band == VRX_HUD_BAND_TOP ? VRX_HUD_TOP_Y
                                     : VRX_QUADS_HEIGHT - VRX_HUD_BOTTOM_UP;
    volatile uint16_t *to = (volatile uint16_t *)BITMAP +
                            (y + row) * BITMAP_WORDS + OFFSET + word;
    const uint16_t *from = &vrx_hud_bands[band][row][word];
    int i;

    for (; rows > 0; rows--) {
        for (i = 0; i < words; i++) {
            to[i] = from[i];
        }
        to += BITMAP_WORDS;
        from += VRX_HUD_BAND_WORDS;
    }
}

/* The middle text, centred; only when it changes. */
static void set_banner(const vrx_hud_race *race)
{
    const char *text = race->shown ? race->banner_text : "";
    int finished = race->banner == VRX_HUD_BANNER_FINISHED;
    int scale = finished ? 3 : 6;
    int shadow = scale / 2;
    int len = (int)strlen(text);
    int x = (320 - (len * VRX_FONT_CELL_W - 1) * scale) / 2;
    int y = MID_Y + (MID_H - 7 * scale) / 2;
    int w = len * VRX_FONT_CELL_W * scale + shadow;
    int from, to;

    if (g_pause_shown >= 0 || strcmp(text, g_banner) == 0) {
        return;
    }
    snprintf(g_banner, sizeof g_banner, "%s", text);
    /* Clear the old text, draw the new one, send what either covers. */
    if (g_banner_w == 0) {
        from = x;
        to = x + w;
    } else if (w == 0) {
        from = g_banner_x;
        to = g_banner_x + g_banner_w;
    } else {
        from = x < g_banner_x ? x : g_banner_x;
        to = x + w > g_banner_x + g_banner_w ? x + w
                                             : g_banner_x + g_banner_w;
    }
    if (g_banner_w > 0) {
        rect(g_banner_x, MID_Y, g_banner_w, MID_H, VRX_HUD_CLEAR);
    }
    g_banner_x = x;
    g_banner_w = w;
    for (; *text != '\0'; text++, x += VRX_FONT_CELL_W * scale) {
        glyph(x + shadow, y + shadow, scale, VRX_HUD_INK, -1, *text);
        glyph(x, y, scale, finished ? VRX_HUD_CYAN : VRX_HUD_GOLD_2,
              -1, *text);
    }
    if (to > from) {
        copy_out(from, MID_Y, to - from, MID_H);
    }
}

/* ---- Plain text -------------------------------------------------------
 *
 * Letters twice as large with a dark shadow, 12 pixels each: three words of
 * the bitmap a row. Only letters that changed are written. */
#define LETTER_W 12
#define LETTER_H 15 /* the shadow's last row included */
#define FIELD    12 /* letters at most */

typedef struct field {
    char text[FIELD + 1]; /* on the screen; rest 0 */
    uint8_t color;
} field;

enum { HALF_PLACE, HALF_LAP, HALF_TIME, HALF_SPEED, HALF_GEAR, HALF_BANNER,
       HALF_FIELDS };
static field g_half[2][HALF_FIELDS];
static field g_trial;

/* x: a multiple of four. */
static void letter(int x, int y, int color, char c)
{
    const uint8_t *columns = vrx_font_glyph(c);
    volatile uint16_t *to =
        (volatile uint16_t *)BITMAP + y * BITMAP_WORDS + OFFSET + x / 4;
    int row, col, pass;

    for (row = 0; row < LETTER_H; row++, to += BITMAP_WORDS) {
        uint16_t words[LETTER_W / 4] = { 0, 0, 0 };

        for (pass = 0; pass < 2; pass++) { /* the shadow, the letter */
            int line = row - (pass == 0);

            if (line < 0 || line >= 14) {
                continue;
            }
            for (col = 0; col < 5; col++) {
                if (columns[col] & (1u << line / 2)) {
                    int left = col * 2 + (pass == 0);

                    vrx_hud_span(words, left, left + 2,
                                 pass == 0 ? VRX_HUD_INK : color);
                }
            }
        }
        to[0] = words[0];
        to[1] = words[1];
        to[2] = words[2];
    }
}

/* `text` in a field of `letters` from column x on; `centred` in it. */
static void field_set(field *f, int x, int y, int letters, bool centred,
                      int color, const char *text)
{
    int len = (int)strlen(text);
    int first = centred && len < letters ? (letters - len) / 2 : 0;
    int i;

    for (i = 0; i < letters; i++) {
        char c = i >= first && i - first < len ? text[i - first] : ' ';

        if (c == (f->text[i] == '\0' ? ' ' : f->text[i]) &&
            (color == f->color || c == ' ')) {
            continue;
        }
        f->text[i] = c;
        letter(x + i * LETTER_W, y, color, c);
    }
    f->color = (uint8_t)color;
}

void sat_hud_trial(const char *text, int color)
{
    /* Between the top band and the middle one. */
    field_set(&g_trial, 160 - 5 * LETTER_W, 69, 10, true, color, text);
}

void sat_hud_half(int half, const vrx_hud_values *hud,
                  const vrx_hud_race *race)
{
    field *f = g_half[half];
    int top = half * (VRX_QUADS_HEIGHT / 2) + 4;
    int bottom = (half + 1) * (VRX_QUADS_HEIGHT / 2) - 12;
    char text[32];

    if (g_pause_shown >= 0) {
        return;
    }
    snprintf(text, sizeof text, "P%d  %d/%d", half + 1, race->place,
             race->cars);
    field_set(&f[HALF_PLACE], LEFT, top + 4, 8, false, VRX_HUD_GOLD_2, text);
    snprintf(text, sizeof text, "LAP %d/%d", race->lap, race->laps);
    field_set(&f[HALF_LAP], LEFT, top + 20, 8, false, VRX_HUD_WHITE, text);
    if (hud->lap_running) {
        vrx_hud_format_current(hud, text, sizeof text);
    } else {
        snprintf(text, sizeof text, "0:00.00");
    }
    field_set(&f[HALF_TIME], 320 - LEFT - 7 * LETTER_W, top + 4, 7, false,
              VRX_HUD_WHITE, text);
    snprintf(text, sizeof text, "%3d KM/H", hud->kmh);
    field_set(&f[HALF_SPEED], 320 - LEFT - 8 * LETTER_W, bottom - 16, 8,
              false, VRX_HUD_WHITE, text);
    snprintf(text, sizeof text, "GEAR %s", vrx_hud_gear_text(hud->gear));
    field_set(&f[HALF_GEAR], LEFT, bottom - 16, 6, false,
              hud->upshift ? VRX_HUD_RED : VRX_HUD_WHITE, text);
    field_set(&f[HALF_BANNER], 160 - 6 * LETTER_W, top + 40, 12, true,
              VRX_HUD_GOLD_2, race->shown ? race->banner_text : "");
}

void sat_hud_pause(const vrx_pause *pause)
{
    int cursor = pause->open ? pause->cursor : -1;
    int i;

    if (cursor == g_pause_shown) {
        return;
    }
    if (g_pause_shown < 0 || cursor < 0) {
        /* The band changes hands: empty, and the next banner is new. */
        rect(0, MID_Y, 320, MID_H, VRX_HUD_CLEAR);
        g_banner[0] = '\0';
        g_banner_x = g_banner_w = 0;
        if (cursor >= 0) {
            rect(PAUSE_X, MID_Y, PAUSE_W, MID_H, VRX_HUD_INK);
        }
        copy_out(0, MID_Y, 320, MID_H);
        /* Fields in that band are gone too: write them all again. */
        memset(g_half, 0, sizeof g_half);
        memset(&g_trial, 0, sizeof g_trial);
    }
    for (i = 0; i < VRX_PAUSE_ITEMS && cursor >= 0; i++) {
        const char *name = vrx_pause_name(i);
        int x = (320 - ((int)strlen(name) * VRX_FONT_CELL_W - 1) * 2) / 2;
        int y = MID_Y + 7 + i * 20;

        if (g_pause_shown >= 0 && i != cursor && i != g_pause_shown) {
            continue;
        }
        for (; *name != '\0'; name++, x += VRX_FONT_CELL_W * 2) {
            glyph(x, y, 2, i == cursor ? VRX_HUD_GOLD_2 : VRX_HUD_WHITE,
                  VRX_HUD_INK, *name);
        }
        copy_out(PAUSE_X, y, PAUSE_W, 14);
    }
    g_pause_shown = cursor;
}

void sat_hud_init(bool panel)
{
    static const vdp2_scrn_bitmap_format_t format = {
        .scroll_screen = VDP2_SCRN_NBG0,
        .ccc = VDP2_SCRN_CCC_PALETTE_16,
        .bitmap_size = VDP2_SCRN_BITMAP_SIZE_512X256,
        .palette_base = VDP2_CRAM_ADDR(0),
        .bitmap_base = BITMAP
    };
    volatile uint16_t *cram = (volatile uint16_t *)VDP2_CRAM_ADDR(0);
    volatile uint32_t *vram = (volatile uint32_t *)BITMAP;
    int i;

    for (i = 0; i < VRX_HUD_COLORS; i++) {
        const uint8_t *c = vrx_hud_colors[i];

        cram[i] = RGB1555(1, c[0] >> 3, c[1] >> 3, c[2] >> 3).raw;
    }
    for (i = 0; i < 256 * BITMAP_WORDS / 2; i++) {
        vram[i] = 0;
    }
    /* One read per cell is enough for 16 colours; the rest is the CPU's. */
    vdp2_vram_cycp_get()->pt[0].raw = 0x4EEEEEEE;
    vdp2_scrn_bitmap_format_set(&format);
    vdp2_scrn_priority_set(VDP2_SCRN_NBG0, 7);
    vdp2_scrn_scroll_x_set(VDP2_SCRN_NBG0, FIX16(0.0f));
    vdp2_scrn_scroll_y_set(VDP2_SCRN_NBG0, FIX16(0.0f));

    memset(g_mid, 0, sizeof g_mid);
    g_banner[0] = '\0';
    g_banner_x = g_banner_w = 0;
    g_pause_shown = -1;
    memset(g_half, 0, sizeof g_half);
    memset(&g_trial, 0, sizeof g_trial);
    if (panel) {
        vrx_hud_panel_init(band_out);
    }
}

void sat_hud_show(bool on)
{
    vdp2_scrn_disp_t layers = vdp2_scrn_display_get();

    vdp2_scrn_display_set(on ? layers | VDP2_SCRN_DISPTP_NBG0
                             : layers & ~VDP2_SCRN_DISPTP_NBG0);
}

void sat_hud_line(const char *text, bool alone)
{
    volatile uint16_t *vram = (volatile uint16_t *)BITMAP;
    uint16_t words[COLUMNS];
    int len = (int)strlen(text), row, i, k, x;

    if (alone) {
        for (i = 0; i < 256 * BITMAP_WORDS; i++) {
            vram[i] = 0;
        }
    }
    for (row = 0; row < VRX_HUD_TOP_Y; row++) {
        memset(words, 0, sizeof words);
        if (len > 0) {
            vrx_hud_span(words, LEFT, LEFT + 4 + len * VRX_FONT_CELL_W,
                         VRX_HUD_INK);
        }
        for (i = 0; i < len && row >= 1 && row < 8; i++) {
            const uint8_t *columns = vrx_font_glyph(text[i]);

            x = LEFT + 2 + i * VRX_FONT_CELL_W;
            for (k = 0; k < 5; k++) {
                if (columns[k] & (1u << (row - 1))) {
                    vrx_hud_span(words, x + k, x + k + 1, VRX_HUD_GOLD_2);
                }
            }
        }
        for (i = 0; i < COLUMNS; i++) {
            vram[row * BITMAP_WORDS + OFFSET + i] = words[i];
        }
    }
}

void sat_hud_update(const vrx_hud_values *hud, const vrx_hud_race *race,
                    bool panel)
{
    vrx_hud_panel_drive(hud);
    vrx_hud_panel_times(panel ? hud : NULL);
    vrx_hud_panel_race(panel ? race : NULL);
    set_banner(race);
}
