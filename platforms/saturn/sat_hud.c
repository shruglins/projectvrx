/* Driver HUD on the VDP2 (S4-7, race panel D-HUD-1). See sat_hud.h. */

#include "sat_hud.h"

#include <yaul.h>

#include <stdio.h>
#include <string.h>

#include "graphics/vrx_font.h"
#include "graphics/vrx_quads.h" /* screen size */
#include "physics/vrx_drivetrain.h"
#include "sat_lwram.h"

/* Bank 0 holds the bitmap: 512x256 pixels, 4 bits each. */
#define BITMAP       VDP2_VRAM_ADDR(0, 0)
#define BITMAP_WORDS 128 /* 16-bit words per row */

/* Palette entries. 0 is transparent. */
enum { CLEAR = 0, PANEL, LABEL, VALUE, BEST, BAR, BAR_EMPTY, BAR_RED };

/* Everything is laid out on 320 columns, centred on a wider screen, with a
 * margin for the television's overscan. All y are screen rows. */
#define OFFSET  ((VRX_QUADS_WIDTH - 320) / 2 / 4) /* words */
#define COLUMNS (320 / 4)                         /* words */

/* Bottom band: the driver panels (lap times; speed, gear, rpm). */
#define TOP     (VRX_QUADS_HEIGHT - 40)
#define HEIGHT  31
#define LEFT    8
#define LAP_W   168
#define DRIVE_X 180
#define DRIVE_W 132
#define BAR_X   (DRIVE_X + 4)
#define BAR_W   (DRIVE_W - 8)
#define BAR_Y   (TOP + 22)

/* Top band: the race panel, place and lap, as on the PC (vrx_hud.c) at
 * half its size. */
#define RACE_Y  9
#define RACE_H  28
#define RACE_W  136
#define LAP_X   (LEFT + 68)
/* Beside it the car damage, in a career with that option (D-CRR-3). */
#define DAMAGE_X (LEFT + RACE_W + 4)
#define DAMAGE_W 56

/* Middle band: the countdown, GO and FINISHED with a dark shadow,
 * transparent around the letters. The PC puts them at 160 of 480 rows,
 * scale 10 (5 finished). Here a little larger than half and centred, so
 * with the chase camera they sit under the yellow start gantry, not on it
 * (D-HUD-1). */
#define MID_H   68 /* the pause menu; scale 6 and its shadow take 44 */
#define MID_Y   (VRX_QUADS_HEIGHT / 2 - MID_H / 2)

/* A copy of each band's rows in RAM, four pixels per word, so the VRAM is
 * only written, in 16-bit words. They change with the figures on them, a few
 * at a time, so they can be in the slow RAM. */
static VRX_SLOW_RAM uint16_t g_bottom[HEIGHT][COLUMNS];
static VRX_SLOW_RAM uint16_t g_top[RACE_H][COLUMNS];
static VRX_SLOW_RAM uint16_t g_mid[MID_H][COLUMNS];

static uint16_t *row_words(int y)
{
    if (y >= TOP) {
        return g_bottom[y - TOP];
    }
    if (y >= MID_Y) {
        return g_mid[y - MID_Y];
    }
    return g_top[y - RACE_Y];
}

typedef struct field {
    int16_t x, y;
    uint8_t scale, color, cells;
    char shown[10];
} field;

enum {
    LAP, NOW, LAST_TIME, BEST_TIME, SPEED, GEAR, RPM, POS_V, LAPS_V,
    DAMAGE_V,
    FIELD_COUNT
};

static const field g_layout[FIELD_COUNT] = {
    [LAP] = { LEFT + 4 + 24, TOP + 4, 1, LABEL, 3, "" },
    [NOW] = { LEFT + 4, TOP + 14, 2, VALUE, 7, "" },
    [LAST_TIME] = { LEFT + 120, TOP + 4, 1, VALUE, 7, "" },
    [BEST_TIME] = { LEFT + 120, TOP + 18, 1, BEST, 7, "" },
    [SPEED] = { DRIVE_X + 4, TOP + 4, 2, VALUE, 3, "" },
    [GEAR] = { DRIVE_X + 93, TOP + 4, 2, VALUE, 1, "" },
    [RPM] = { DRIVE_X + 106, TOP + 4, 1, VALUE, 4, "" },
    [POS_V] = { LEFT + 4, RACE_Y + 12, 2, VALUE, 5, "" },
    [LAPS_V] = { LAP_X, RACE_Y + 12, 2, VALUE, 5, "" },
    [DAMAGE_V] = { DAMAGE_X + 4, RACE_Y + 12, 2, VALUE, 4, "" },
};
static field g_field[FIELD_COUNT];
static int g_fill, g_fill_color;
static bool g_race_on, g_damage_on;
static char g_banner[16];
static int g_banner_x, g_banner_w; /* columns the middle text covers */
static int g_pause_shown; /* cursor of the pause menu shown, -1 = none */

#define PAUSE_W 120
#define PAUSE_X ((320 - PAUSE_W) / 2)

/* Columns x0..x1-1 of one row, a word (four pixels) at a time; pixel 0 of
 * a word is its top four bits. */
static void span(uint16_t *words, int x0, int x1, int color)
{
    uint16_t four = (uint16_t)(color * 0x1111);

    while (x0 < x1) {
        int a = x0 & 3;
        int b = a + (x1 - x0) < 4 ? a + (x1 - x0) : 4;
        uint16_t *p = &words[x0 >> 2];

        if (a == 0 && b == 4) {
            *p = four;
        } else {
            uint16_t mask = (uint16_t)((0xFFFFu >> (a * 4)) &
                                       ~(0xFFFFu >> (b * 4)));

            *p = (uint16_t)((*p & ~mask) | (four & mask));
        }
        x0 += b - a;
    }
}

static void rect(int x, int y, int w, int h, int color)
{
    int py;

    for (py = y; py < y + h; py++) {
        span(row_words(py), x, x + w, color);
    }
}

static void copy_out(int x, int y, int w, int h)
{
    volatile uint16_t *vram = (volatile uint16_t *)BITMAP;
    int first = x >> 2, last = (x + w - 1) >> 2;
    int i, row;

    for (row = y; row < y + h; row++) {
        const uint16_t *words = row_words(row);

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

static void label(int x, int y, const char *text)
{
    for (; *text != '\0'; text++, x += VRX_FONT_CELL_W) {
        glyph(x, y, 1, LABEL, PANEL, *text);
    }
}

/* Only the characters that differ from what is on the screen. */
static void set_field(int index, const char *text)
{
    field *f = &g_field[index];
    int i, x = f->x, width = VRX_FONT_CELL_W * f->scale;

    for (i = 0; i < f->cells && text[i] != '\0'; i++, x += width) {
        if (f->shown[i] != text[i]) {
            f->shown[i] = text[i];
            glyph(x, f->y, f->scale, f->color, PANEL, text[i]);
            copy_out(x, f->y, width, 7 * f->scale);
        }
    }
}

static void set_bar(int fill, int color)
{
    int from = fill < g_fill ? fill : g_fill;
    int to = fill > g_fill ? fill : g_fill;

    if (color != g_fill_color) {
        from = 0;
    }
    if (from < to) {
        rect(BAR_X + from, BAR_Y, to - from, 5, BAR_EMPTY);
        if (fill > from) {
            rect(BAR_X + from, BAR_Y, fill - from, 5, color);
        }
        copy_out(BAR_X + from, BAR_Y, to - from, 5);
    }
    g_fill = fill;
    g_fill_color = color;
}

/* The race panel's background and labels, or nothing. */
static void race_panel(bool on)
{
    rect(LEFT, RACE_Y, RACE_W, RACE_H, CLEAR);
    if (on) {
        rect(LEFT, RACE_Y, RACE_W, RACE_H, PANEL);
        label(LEFT + 4, RACE_Y + 3, "POS");
        label(LAP_X, RACE_Y + 3, "LAP");
    }
    memset(g_field[POS_V].shown, 0, sizeof g_field[POS_V].shown);
    memset(g_field[LAPS_V].shown, 0, sizeof g_field[LAPS_V].shown);
    copy_out(LEFT, RACE_Y, RACE_W, RACE_H);
    g_race_on = on;
}

/* The damage panel's background and label, or nothing. */
static void damage_panel(bool on)
{
    rect(DAMAGE_X, RACE_Y, DAMAGE_W, RACE_H, on ? PANEL : CLEAR);
    if (on) {
        label(DAMAGE_X + 4, RACE_Y + 3, "DAMAGE");
    }
    memset(g_field[DAMAGE_V].shown, 0, sizeof g_field[DAMAGE_V].shown);
    copy_out(DAMAGE_X, RACE_Y, DAMAGE_W, RACE_H);
    g_damage_on = on;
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
        rect(g_banner_x, MID_Y, g_banner_w, MID_H, CLEAR);
    }
    g_banner_x = x;
    g_banner_w = w;
    for (; *text != '\0'; text++, x += VRX_FONT_CELL_W * scale) {
        glyph(x + shadow, y + shadow, scale, PANEL, -1, *text);
        glyph(x, y, scale, finished ? BEST : BAR, -1, *text);
    }
    if (to > from) {
        copy_out(from, MID_Y, to - from, MID_H);
    }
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
        rect(0, MID_Y, 320, MID_H, CLEAR);
        g_banner[0] = '\0';
        g_banner_x = g_banner_w = 0;
        if (cursor >= 0) {
            rect(PAUSE_X, MID_Y, PAUSE_W, MID_H, PANEL);
        }
        copy_out(0, MID_Y, 320, MID_H);
    }
    for (i = 0; i < VRX_PAUSE_ITEMS && cursor >= 0; i++) {
        const char *name = vrx_pause_name(i);
        int x = (320 - ((int)strlen(name) * VRX_FONT_CELL_W - 1) * 2) / 2;
        int y = MID_Y + 7 + i * 20;

        if (g_pause_shown >= 0 && i != cursor && i != g_pause_shown) {
            continue;
        }
        for (; *name != '\0'; name++, x += VRX_FONT_CELL_W * 2) {
            glyph(x, y, 2, i == cursor ? BAR : VALUE, PANEL, *name);
        }
        copy_out(PAUSE_X, y, PAUSE_W, 14);
    }
    g_pause_shown = cursor;
}

void sat_hud_init(void)
{
    /* As on the PC (vrx_hud.c). */
    static const uint8_t colors[][3] = {
        { 0, 0, 0 },      { 16, 18, 24 },   { 150, 160, 175 },
        { 240, 240, 240 }, { 120, 220, 255 }, { 235, 190, 60 },
        { 50, 54, 64 },   { 235, 80, 60 }
    };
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

    for (i = 0; i < (int)(sizeof colors / sizeof colors[0]); i++) {
        cram[i] = RGB1555(1, colors[i][0] >> 3, colors[i][1] >> 3,
                          colors[i][2] >> 3).raw;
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

    memcpy(g_field, g_layout, sizeof g_field);
    memset(g_bottom, 0, sizeof g_bottom);
    memset(g_top, 0, sizeof g_top);
    memset(g_mid, 0, sizeof g_mid);
    g_race_on = g_damage_on = false;
    g_banner[0] = '\0';
    g_banner_x = g_banner_w = 0;
    g_pause_shown = -1;
    rect(LEFT, TOP, LAP_W, HEIGHT, PANEL);
    label(LEFT + 4, TOP + 4, "LAP");
    label(LEFT + 92, TOP + 4, "LAST");
    label(LEFT + 92, TOP + 18, "BEST");
    rect(DRIVE_X, TOP, DRIVE_W, HEIGHT, PANEL);
    label(DRIVE_X + 41, TOP + 11, "KM/H");
    label(DRIVE_X + 68, TOP + 11, "GEAR");
    label(DRIVE_X + 112, TOP + 13, "RPM");
    rect(BAR_X, BAR_Y, BAR_W, 5, BAR_EMPTY);
    g_fill = 0;
    g_fill_color = BAR;
    copy_out(0, TOP, 320, HEIGHT);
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
    for (row = 0; row < RACE_Y; row++) {
        memset(words, 0, sizeof words);
        if (len > 0) {
            span(words, LEFT, LEFT + 4 + len * VRX_FONT_CELL_W, PANEL);
        }
        for (i = 0; i < len && row >= 1 && row < 8; i++) {
            const uint8_t *columns = vrx_font_glyph(text[i]);

            x = LEFT + 2 + i * VRX_FONT_CELL_W;
            for (k = 0; k < 5; k++) {
                if (columns[k] & (1u << (row - 1))) {
                    span(words, x + k, x + k + 1, BAR);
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
    bool on = panel && race->shown != 0;

    char text[16];
    int redline = VRX_DRIVETRAIN_REDLINE_RPM >> 16;
    int fill = hud->rpm <= 0 ? 0 : hud->rpm * BAR_W / redline;

    snprintf(text, sizeof text, "%-3u", hud->lap);
    set_field(LAP, text);
    vrx_hud_format_current(hud, text, sizeof text);
    set_field(NOW, text);
    vrx_hud_format_time(hud->last_ticks, text, sizeof text);
    set_field(LAST_TIME, text);
    vrx_hud_format_time(hud->best_ticks, text, sizeof text);
    set_field(BEST_TIME, text);
    snprintf(text, sizeof text, "%3d", hud->kmh);
    set_field(SPEED, text);
    set_field(GEAR, vrx_hud_gear_text(hud->gear));
    snprintf(text, sizeof text, "%4d", hud->rpm);
    set_field(RPM, text);
    set_bar(fill > BAR_W ? BAR_W : fill, hud->upshift ? BAR_RED : BAR);

    if (on != g_race_on) {
        race_panel(on);
    }
    if (g_race_on) {
        char value[8];

        snprintf(value, sizeof value, "%d/%d", race->place, race->cars);
        snprintf(text, sizeof text, "%-5s", value);
        set_field(POS_V, text);
        snprintf(value, sizeof value, "%d/%d", race->lap, race->laps);
        snprintf(text, sizeof text, "%-5s", value);
        set_field(LAPS_V, text);
    }
    if ((on && race->damage >= 0) != g_damage_on) {
        damage_panel(!g_damage_on);
    }
    if (g_damage_on) {
        snprintf(text, sizeof text, "%3d%%", race->damage);
        set_field(DAMAGE_V, text);
    }
    set_banner(race);
}
