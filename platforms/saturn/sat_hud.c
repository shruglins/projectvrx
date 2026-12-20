/* Driver HUD on the VDP2 (S4-7). See sat_hud.h. */

#include "sat_hud.h"

#include <yaul.h>

#include <stdio.h>
#include <string.h>

#include "graphics/vrx_font.h"
#include "graphics/vrx_quads.h" /* screen size */
#include "physics/vrx_drivetrain.h"

/* Bank 0 holds the bitmap: 512x256 pixels, 4 bits each. */
#define BITMAP       VDP2_VRAM_ADDR(0, 0)
#define BITMAP_WORDS 128 /* 16-bit words per row */

/* Palette entries. 0 is transparent. */
enum { PANEL = 1, LABEL, VALUE, BEST, BAR, BAR_EMPTY, BAR_RED };

/* Panel rows; a margin for the television's overscan. The panels are laid
 * out on 320 columns, centred on a wider screen. */
#define TOP     (VRX_QUADS_HEIGHT - 40)
#define OFFSET  ((VRX_QUADS_WIDTH - 320) / 2 / 4) /* words */
#define HEIGHT  31
#define LEFT    8
#define LAP_W   168
#define DRIVE_X 180
#define DRIVE_W 132
#define BAR_X   (DRIVE_X + 4)
#define BAR_W   (DRIVE_W - 8)

/* A copy of the HUD's rows in RAM, four pixels per word, so the VRAM is
 * only written, in 16-bit words. */
static uint16_t g_rows[HEIGHT][320 / 4];

typedef struct field {
    int16_t x, y; /* y from TOP */
    uint8_t scale, color, cells;
    char shown[10];
} field;

enum { LAP, NOW, LAST_TIME, BEST_TIME, SPEED, GEAR, RPM, FIELD_COUNT };

static const field g_layout[FIELD_COUNT] = {
    [LAP] = { LEFT + 4 + 24, 4, 1, LABEL, 3, "" },
    [NOW] = { LEFT + 4, 14, 2, VALUE, 7, "" },
    [LAST_TIME] = { LEFT + 120, 4, 1, VALUE, 7, "" },
    [BEST_TIME] = { LEFT + 120, 18, 1, BEST, 7, "" },
    [SPEED] = { DRIVE_X + 4, 4, 2, VALUE, 3, "" },
    [GEAR] = { DRIVE_X + 93, 4, 2, VALUE, 1, "" },
    [RPM] = { DRIVE_X + 106, 4, 1, VALUE, 4, "" },
};
static field g_field[FIELD_COUNT];
static int g_fill, g_fill_color;

static void rect(int x, int y, int w, int h, int color)
{
    int px, py;

    for (py = y; py < y + h; py++) {
        for (px = x; px < x + w; px++) {
            int shift = 12 - (px & 3) * 4;
            uint16_t *p = &g_rows[py][px >> 2];

            *p = (uint16_t)((*p & ~(15 << shift)) | color << shift);
        }
    }
}

static void copy_out(int x, int y, int w, int h)
{
    volatile uint16_t *vram = (volatile uint16_t *)BITMAP;
    int first = x >> 2, last = (x + w - 1) >> 2;
    int i, row;

    for (row = y; row < y + h; row++) {
        for (i = first; i <= last; i++) {
            vram[(TOP + row) * BITMAP_WORDS + OFFSET + i] = g_rows[row][i];
        }
    }
}

static void glyph(int x, int y, int scale, int color, char c)
{
    const uint8_t *columns = vrx_font_glyph(c);
    int col, row;

    rect(x, y, VRX_FONT_CELL_W * scale, 7 * scale, PANEL);
    for (col = 0; col < 5; col++) {
        for (row = 0; row < 7; row++) {
            if (columns[col] & (1u << row)) {
                rect(x + col * scale, y + row * scale, scale, scale, color);
            }
        }
    }
}

static void label(int x, int y, const char *text)
{
    for (; *text != '\0'; text++, x += VRX_FONT_CELL_W) {
        glyph(x, y, 1, LABEL, *text);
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
            glyph(x, f->y, f->scale, f->color, text[i]);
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
        rect(BAR_X + from, 22, to - from, 5, BAR_EMPTY);
        if (fill > from) {
            rect(BAR_X + from, 22, fill - from, 5, color);
        }
        copy_out(BAR_X + from, 22, to - from, 5);
    }
    g_fill = fill;
    g_fill_color = color;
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
    memset(g_rows, 0, sizeof g_rows);
    rect(LEFT, 0, LAP_W, HEIGHT, PANEL);
    label(LEFT + 4, 4, "LAP");
    label(LEFT + 92, 4, "LAST");
    label(LEFT + 92, 18, "BEST");
    rect(DRIVE_X, 0, DRIVE_W, HEIGHT, PANEL);
    label(DRIVE_X + 41, 11, "KM/H");
    label(DRIVE_X + 68, 11, "GEAR");
    label(DRIVE_X + 112, 13, "RPM");
    rect(BAR_X, 22, BAR_W, 5, BAR_EMPTY);
    g_fill = 0;
    g_fill_color = BAR;
    copy_out(0, 0, 320, HEIGHT);
}

void sat_hud_show(bool on)
{
    vdp2_scrn_disp_t layers = vdp2_scrn_display_get();

    vdp2_scrn_display_set(on ? layers | VDP2_SCRN_DISPTP_NBG0
                             : layers & ~VDP2_SCRN_DISPTP_NBG0);
}

void sat_hud_update(const vrx_hud_values *hud)
{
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
    snprintf(text, sizeof text, "%d", hud->gear);
    set_field(GEAR, text);
    snprintf(text, sizeof text, "%4d", hud->rpm);
    set_field(RPM, text);
    set_bar(fill > BAR_W ? BAR_W : fill, hud->upshift ? BAR_RED : BAR);
}
