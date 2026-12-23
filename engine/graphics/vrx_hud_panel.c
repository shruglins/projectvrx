/* The race HUD (D-HUD-3). See vrx_hud_panel.h. */

#include "graphics/vrx_hud_panel.h"

#include <stddef.h>
#include <stdio.h>
#include <string.h>

#include "core/vrx_slow_ram.h"
#include "graphics/vrx_font.h"
#include "graphics/vrx_hud_digits.h"
#include "physics/vrx_drivetrain.h"

const uint8_t vrx_hud_colors[VRX_HUD_COLORS][3] = {
    { 0, 0, 0 },      { 14, 12, 24 },    { 255, 244, 150 }, { 255, 208, 40 },
    { 255, 150, 20 }, { 230, 84, 16 },   { 248, 248, 248 }, { 176, 184, 200 },
    { 110, 220, 255 }, { 70, 220, 90 },  { 248, 40, 40 },   { 150, 16, 24 },
    { 58, 58, 78 }
};

/* Screen rows below are those of a screen of 240. */
#define BOTTOM_Y (240 - VRX_HUD_BOTTOM_UP)

vrx_hud_band vrx_hud_bands[VRX_HUD_BANDS] VRX_SLOW_RAM;
static vrx_hud_changed g_changed;

/* What is drawn between these columns only. */
static int g_clip0, g_clip1;

static uint16_t *row_words(int y)
{
    return y >= BOTTOM_Y
               ? vrx_hud_bands[VRX_HUD_BAND_BOTTOM][y - BOTTOM_Y]
               : vrx_hud_bands[VRX_HUD_BAND_TOP][y - VRX_HUD_TOP_Y];
}

static void changed(int x0, int x1, int y, int h)
{
    int band = y >= BOTTOM_Y;

    if (g_changed != NULL) {
        g_changed(band, x0 >> 2, y - (band ? BOTTOM_Y : VRX_HUD_TOP_Y),
                  ((x1 + 3) >> 2) - (x0 >> 2), h);
    }
}

/* The pixels of word `word` from column x0 to x1 - 1. */
static uint16_t word_mask(int word, int x0, int x1)
{
    int a = x0 - word * 4, b = x1 - word * 4;

    a = a < 0 ? 0 : a > 4 ? 4 : a;
    b = b < 0 ? 0 : b > 4 ? 4 : b;
    return a >= b ? 0
                  : (uint16_t)((0xFFFFu >> (a * 4)) & ~(0xFFFFu >> (b * 4)));
}

void vrx_hud_span(uint16_t *words, int x0, int x1, int color)
{
    uint16_t four = (uint16_t)(color * 0x1111);

    while (x0 < x1) {
        int word = x0 >> 2;
        uint16_t mask = word_mask(word, x0, x1);

        words[word] = (uint16_t)((words[word] & ~mask) | (four & mask));
        x0 = (word + 1) * 4;
    }
}

static void rect(int x0, int x1, int y, int h, int color)
{
    for (; h > 0; h--, y++) {
        vrx_hud_span(row_words(y), x0, x1, color);
    }
}

/* ---- Large numbers ------------------------------------------------------ */

/* Every character with its colours and dark edge, made once: drawing one is
 * then a copy. The gear is there twice, white and red. */
enum { GEAR_RED = VRX_HUD_FONT_COUNT, LOOKS };
#define ART_WORDS  12000
#define GLYPH_ROWS 40 /* of the largest, with its edge */

typedef struct look {
    uint8_t font, gold; /* gold: shaded, else `color` */
    uint8_t color;
} look;

static const look g_look[LOOKS] = {
    [VRX_HUD_FONT_PLACE] = { VRX_HUD_FONT_PLACE, 1, 0 },
    [VRX_HUD_FONT_CARS] = { VRX_HUD_FONT_CARS, 0, VRX_HUD_WHITE },
    [VRX_HUD_FONT_LAP] = { VRX_HUD_FONT_LAP, 0, VRX_HUD_WHITE },
    [VRX_HUD_FONT_TIME] = { VRX_HUD_FONT_TIME, 0, VRX_HUD_WHITE },
    [VRX_HUD_FONT_SPEED] = { VRX_HUD_FONT_SPEED, 1, 0 },
    [VRX_HUD_FONT_GEAR] = { VRX_HUD_FONT_GEAR, 0, VRX_HUD_WHITE },
    [GEAR_RED] = { VRX_HUD_FONT_GEAR, 0, VRX_HUD_RED },
};

static VRX_SLOW_RAM uint16_t g_art[ART_WORDS];
static uint16_t g_art_first[LOOKS]; /* word of a look's first character */
static int g_art_made;

/* Words across a character with its edge. */
static int art_words(const vrx_hud_font *f)
{
    return (f->width + 2 * f->outline + 3) >> 2;
}

static int art_rows(const vrx_hud_font *f)
{
    return f->height + 2 * f->outline;
}

static void make_glyph(uint16_t *to, const look *l, const uint8_t *bits)
{
    static const uint8_t gold[5] = { VRX_HUD_GOLD_1, VRX_HUD_GOLD_2,
                                     VRX_HUD_GOLD_2, VRX_HUD_GOLD_3,
                                     VRX_HUD_GOLD_4 };
    const vrx_hud_font *f = &vrx_hud_fonts[l->font];
    uint64_t lit[GLYPH_ROWS], edge;
    int edge_w = f->outline, rows = art_rows(f), words = art_words(f);
    int row, i, x;

    memset(lit, 0, sizeof lit);
    for (row = 0; row < f->height; row++) {
        for (i = 0; i < f->stride; i++) {
            lit[row + edge_w] |= (uint64_t)*bits++ << (56 - 8 * i);
        }
        lit[row + edge_w] >>= edge_w;
    }
    for (row = 0; row < rows; row++) {
        int color = l->gold ? gold[(row - edge_w < 0 ? 0
                                    : row - edge_w >= f->height
                                        ? f->height - 1
                                        : row - edge_w) * 5 / f->height]
                            : l->color;

        edge = 0;
        for (i = row - edge_w; i <= row + edge_w; i++) {
            if (i >= 0 && i < rows) {
                edge |= lit[i];
            }
        }
        for (i = 0; i < edge_w; i++) {
            edge |= edge << 1 | edge >> 1;
        }
        for (x = 0; x < words * 4; x++) {
            uint64_t bit = (uint64_t)1 << (63 - x);
            int c = lit[row] & bit ? color : edge & bit ? VRX_HUD_INK : 0;

            to[x >> 2] = (uint16_t)(to[x >> 2] << 4 | c);
        }
        to += words;
    }
}

static void make_art(void)
{
    int used = 0, i, k;

    if (g_art_made) {
        return;
    }
    g_art_made = 1;
    for (i = 0; i < LOOKS; i++) {
        const vrx_hud_font *f = &vrx_hud_fonts[g_look[i].font];
        int size = art_words(f) * art_rows(f);

        g_art_first[i] = (uint16_t)used;
        for (k = 0; f->chars[k] != '\0' && used + size <= ART_WORDS; k++) {
            make_glyph(&g_art[used], &g_look[i],
                       &vrx_hud_digit_bits[f->first +
                                           k * f->stride * f->height]);
            used += size;
        }
    }
}

/* One character inside the clip columns. Its edge only fills what is clear,
 * so the characters beside it may be drawn before or after. */
static void glyph(int lk, int x, int y, char c)
{
    const vrx_hud_font *f = &vrx_hud_fonts[g_look[lk].font];
    const char *at = strchr(f->chars, c);
    int words = art_words(f), rows = art_rows(f), size = words * rows;
    const uint16_t *art;
    int x0 = x - f->outline, shift = (x0 & 3) * 4, first = x0 >> 2;
    int from, to, row, i;
    uint16_t clip[16];

    if (c == '\0' || at == NULL) {
        return;
    }
    art = &g_art[g_art_first[lk] + (int)(at - f->chars) * size];
    from = g_clip0 >> 2 > first ? (g_clip0 >> 2) - first : 0;
    to = (g_clip1 + 3) >> 2 < first + words + 1
             ? ((g_clip1 + 3) >> 2) - first : words + 1;
    for (i = from; i < to; i++) {
        clip[i] = word_mask(first + i, g_clip0, g_clip1);
    }
    for (row = 0; row < rows; row++, art += words) {
        uint16_t *p = row_words(y - f->outline + row) + first;

        for (i = from; i < to; i++) {
            uint32_t pair = (uint32_t)(i > 0 ? art[i - 1] : 0) << 16 |
                            (i < words ? art[i] : 0);
            uint32_t w = pair >> shift & clip[i];
            uint32_t fill, clear;

            if (w == 0) {
                continue;
            }
            /* Colours above VRX_HUD_INK go over everything. */
            fill = (w >> 1 | w >> 2 | w >> 3) & 0x1111u;
            fill *= 15u;
            clear = p[i];
            clear = (clear | clear >> 1 | clear >> 2 | clear >> 3) & 0x1111u;
            clear = ~(clear * 15u);
            p[i] = (uint16_t)((p[i] & ~fill) | (w & (fill | clear)));
        }
    }
}

typedef struct number {
    uint8_t look;
    uint8_t right;     /* x is the right end */
    int16_t x, y;
} number;

static int number_step(const vrx_hud_font *f, char c)
{
    return c == ':' || c == '.' ? f->mark_advance : f->advance;
}

/* The columns a character covers, its edge included. */
static int char_end(const vrx_hud_font *f, int x)
{
    return x + f->width + f->outline;
}

/* `text` in place of `shown`, which is updated: the characters from the
 * first to the last that differ, or all if their places move. lk: the look,
 * for the gear's two colours. */
#define SHOWN 12
static void set_number(const number *n, int lk, char *shown, const char *text)
{
    const vrx_hud_font *f = &vrx_hud_fonts[g_look[n->look].font];
    int len = (int)strlen(text), old = (int)strlen(shown);
    int start = n->x, old_start = n->x;
    int first = 0, last = len - 1, x, i, x0, x1;

    if (strcmp(shown, text) == 0) {
        return;
    }
    if (n->right) {
        start += 2; /* the gap after the last one */
        old_start = start;
        for (i = 0; i < len; i++) {
            start -= number_step(f, text[i]);
        }
        for (i = 0; i < old; i++) {
            old_start -= number_step(f, shown[i]);
        }
    }
    if (len == old && start == old_start) {
        while (text[first] == shown[first]) {
            first++;
        }
        while (text[last] == shown[last]) {
            last--;
        }
    }
    x0 = start < old_start ? start : old_start;
    for (i = 0; i < first; i++) {
        x0 += number_step(f, text[i]);
    }
    x1 = 0;
    for (i = 0, x = start; i <= last; x += number_step(f, text[i]), i++) {
        x1 = char_end(f, x);
    }
    for (i = 0, x = old_start; i < old && len != old;
         x += number_step(f, shown[i]), i++) {
        x1 = char_end(f, x) > x1 ? char_end(f, x) : x1;
    }
    g_clip0 = x0 - f->outline;
    g_clip1 = x1;
    rect(g_clip0, g_clip1, n->y - f->outline, art_rows(f), VRX_HUD_CLEAR);
    for (i = 0, x = start; i < len; x += number_step(f, text[i]), i++) {
        if (char_end(f, x) > g_clip0 && x - f->outline < g_clip1) {
            glyph(lk, x, n->y, text[i]);
        }
    }
    changed(g_clip0, g_clip1, n->y - f->outline, art_rows(f));
    snprintf(shown, SHOWN, "%s", text);
}

/* ---- Small text --------------------------------------------------------- */

/* The game's 5x7 font with a dark edge of one pixel. */
static void small(int x, int y, int scale, int color, const char *text)
{
    int pass, i, col, row;

    for (pass = 0; pass < 2; pass++) {
        int edge = pass == 0;

        for (i = 0; text[i] != '\0'; i++) {
            const uint8_t *columns = vrx_font_glyph(text[i]);

            for (row = 0; row < 7; row++) {
                for (col = 0; col < 5; col++) {
                    int end = col, left = x + (i * VRX_FONT_CELL_W + col) *
                                                  scale;

                    while (end < 5 && (columns[end] & (1u << row))) {
                        end++;
                    }
                    if (end > col) {
                        rect(left - edge, left + (end - col) * scale + edge,
                             y + row * scale - edge, scale + 2 * edge,
                             edge ? VRX_HUD_INK : color);
                        col = end;
                    }
                }
            }
        }
    }
}

/* A text of up to `cells` characters in place of the one shown. */
static void set_small(int x, int y, int cells, int color, char *shown,
                      const char *text)
{
    int x1 = x + cells * VRX_FONT_CELL_W;

    if (strcmp(shown, text) != 0) {
        rect(x - 1, x1, y - 1, 9, VRX_HUD_CLEAR);
        small(x, y, 1, color, text);
        changed(x - 1, x1, y - 1, 9);
        snprintf(shown, SHOWN, "%s", text);
    }
}

/* ---- The parts ---------------------------------------------------------- */

#define PLACE_X 11
#define PLACE_Y 12
#define CARS_X  42
#define CARS_Y  34
static const number g_lap = { VRX_HUD_FONT_LAP, 0, 82, 24 };
static const number g_now = { VRX_HUD_FONT_TIME, 1, 307, 12 };
static const number g_speed = { VRX_HUD_FONT_SPEED, 1, 259, 201 };
static const number g_gear = { VRX_HUD_FONT_GEAR, 0, 296, 200 };

/* Last and best lap, 7 characters. */
#define TIME_X 269
#define LAST_Y 36
#define BEST_Y 48

#define DAMAGE_X     12
#define DAMAGE_Y     56
#define DAMAGE_CELLS 11 /* "DAMAGE 100%" */

/* The rev bars: slanted, growing to the right. The last are red, from the
 * upshift speed on. */
#define BARS      18
#define BAR_X     196
#define BAR_STEP  6
#define BAR_W     4
#define BAR_END   196 /* the row under them */
#define BAR_LOW   6
#define BAR_GROW  13
#define BAR_GREEN 9
#define RPM(x)    ((x) >> 16)

static struct {
    int times_on, race_on;
    char now[SHOWN], last[SHOWN], best[SHOWN];
    char speed[SHOWN], gear[SHOWN];
    char place[SHOWN], cars[SHOWN], lap[SHOWN], damage[SHOWN];
    int damage_color;
    int bars, upshift; /* bars lit; all of them red */
} g_shown;

static int bar_height(int i)
{
    return BAR_LOW + i * BAR_GROW / (BARS - 1);
}

/* A slanted block standing on the row above `end`. */
static void slanted(int x, int w, int end, int h, int color)
{
    int up;

    for (up = 0; up < h; up++) {
        int lean = (2 * up + 5) / 10; /* a fifth, rounded */

        vrx_hud_span(row_words(end - 1 - up), x + lean, x + lean + w, color);
    }
}

static void bar(int i, int lit, int upshift)
{
    int red = (i + 1) * RPM(VRX_DRIVETRAIN_REDLINE_RPM) >
              BARS * RPM(VRX_DRIVETRAIN_UPSHIFT_RPM);
    int x = BAR_X + i * BAR_STEP, h = bar_height(i);
    int color = !lit ? (red ? VRX_HUD_RED_OFF : VRX_HUD_OFF)
                : red || upshift ? VRX_HUD_RED
                : i >= BAR_GREEN ? VRX_HUD_GOLD_2 : VRX_HUD_GREEN;

    slanted(x, BAR_W, BAR_END, h, color);
    changed(x, x + BAR_W + (h + 4) / 5, BAR_END - h, h);
}

static void set_bars(int bars, int upshift)
{
    int i;

    for (i = 0; i < BARS; i++) {
        int lit = i < bars, was = i < g_shown.bars;

        if (lit != was || (lit && upshift != g_shown.upshift)) {
            bar(i, lit, upshift);
        }
    }
    g_shown.bars = bars;
    g_shown.upshift = upshift;
}

void vrx_hud_panel_init(vrx_hud_changed on_change)
{
    int i;

    make_art();
    g_changed = NULL;
    memset(vrx_hud_bands, 0, sizeof vrx_hud_bands);
    memset(&g_shown, 0, sizeof g_shown);
    small(268, 204, 1, VRX_HUD_GOLD_2, "GEAR");
    small(268, 222, 1, VRX_HUD_WHITE, "KM/H");
    for (i = 0; i < BARS; i++) {
        slanted(BAR_X + i * BAR_STEP - 1, BAR_W + 3, BAR_END + 1,
                bar_height(i) + 2, VRX_HUD_INK);
    }
    for (i = 0; i < BARS; i++) {
        bar(i, 0, 0);
    }
    g_changed = on_change;
    changed(0, VRX_HUD_BAND_W, VRX_HUD_TOP_Y, VRX_HUD_BAND_ROWS);
    changed(0, VRX_HUD_BAND_W, BOTTOM_Y, VRX_HUD_BAND_ROWS);
}

void vrx_hud_panel_drive(const vrx_hud_values *hud)
{
    int red = RPM(VRX_DRIVETRAIN_REDLINE_RPM);
    int rpm = hud->rpm < 0 ? 0 : hud->rpm > red ? red : hud->rpm;
    char text[SHOWN];

    snprintf(text, sizeof text, "%d",
             hud->kmh < 0 ? 0 : hud->kmh > 999 ? 999 : hud->kmh);
    set_number(&g_speed, VRX_HUD_FONT_SPEED, g_shown.speed, text);
    if ((hud->upshift != 0) != g_shown.upshift) {
        g_shown.gear[0] = '\0'; /* in the other colour */
    }
    set_number(&g_gear, hud->upshift ? GEAR_RED : VRX_HUD_FONT_GEAR,
               g_shown.gear, vrx_hud_gear_text(hud->gear));
    set_bars((rpm * BARS + red / 2) / red, hud->upshift != 0);
}

/* A half of the top band, emptied. */
static void clear_top(int x0, int x1)
{
    rect(x0, x1, VRX_HUD_TOP_Y, VRX_HUD_BAND_ROWS, VRX_HUD_CLEAR);
    changed(x0, x1, VRX_HUD_TOP_Y, VRX_HUD_BAND_ROWS);
}

/* Times have room for seven characters. */
static const char *time_text(char *text)
{
    return strlen(text) > 7 ? "9:59.99" : text;
}

void vrx_hud_panel_times(const vrx_hud_values *hud)
{
    char text[24];

    if ((hud != NULL) != g_shown.times_on) {
        clear_top(VRX_HUD_SPLIT, VRX_HUD_BAND_W);
        g_shown.now[0] = g_shown.last[0] = g_shown.best[0] = '\0';
        g_shown.times_on = hud != NULL;
        if (hud != NULL) {
            small(210, 13, 1, VRX_HUD_GOLD_2, "TIME");
            small(222, LAST_Y, 1, VRX_HUD_GREY, "LAST");
            small(222, BEST_Y, 1, VRX_HUD_CYAN, "BEST");
            changed(209, 247, 12, BEST_Y + 8 - 12);
        }
    }
    if (hud == NULL) {
        return;
    }
    /* Zeros before the first crossing of the line: large dashes run into the
     * colon. */
    vrx_hud_format_current(hud, text, (int)sizeof text);
    set_number(&g_now, VRX_HUD_FONT_TIME, g_shown.now,
               hud->lap_running ? time_text(text) : "0:00.00");
    vrx_hud_format_time(hud->last_ticks, text, (int)sizeof text);
    set_small(TIME_X, LAST_Y, 7, VRX_HUD_WHITE, g_shown.last,
              time_text(text));
    vrx_hud_format_time(hud->best_ticks, text, (int)sizeof text);
    set_small(TIME_X, BEST_Y, 7, VRX_HUD_CYAN, g_shown.best,
              time_text(text));
}

/* "1ST" and "/6" stand under the slant of one another: drawn together. */
static void set_place(int place, int cars)
{
    static const char *const ending[] = { "TH", "ST", "ND", "RD" };
    char a[SHOWN], b[SHOWN];

    if (cars < 2) { /* alone: no place */
        if (g_shown.place[0] != '\0') {
            rect(9, 80, 10, 40, VRX_HUD_CLEAR);
            changed(9, 80, 10, 40);
            g_shown.place[0] = g_shown.cars[0] = '\0';
        }
        return;
    }
    snprintf(a, sizeof a, "%d", place);
    snprintf(b, sizeof b, "/%d", cars);
    if (strcmp(a, g_shown.place) == 0 && strcmp(b, g_shown.cars) == 0) {
        return;
    }
    rect(9, 80, 10, 40, VRX_HUD_CLEAR);
    small(45, 13, 2, VRX_HUD_WHITE,
          ending[place >= 1 && place <= 3 ? place : 0]);
    g_clip0 = 0;
    g_clip1 = 80;
    glyph(VRX_HUD_FONT_PLACE, PLACE_X, PLACE_Y, a[0]);
    glyph(VRX_HUD_FONT_CARS, CARS_X, CARS_Y, '/');
    glyph(VRX_HUD_FONT_CARS, CARS_X + vrx_hud_fonts[VRX_HUD_FONT_CARS].advance,
          CARS_Y, b[1]);
    changed(9, 80, 10, 40);
    snprintf(g_shown.place, SHOWN, "%s", a);
    snprintf(g_shown.cars, SHOWN, "%s", b);
}

void vrx_hud_panel_race(const vrx_hud_race *race)
{
    int on = race != NULL && race->shown;
    char text[SHOWN];

    if (on != g_shown.race_on) {
        clear_top(0, VRX_HUD_SPLIT);
        g_shown.place[0] = g_shown.cars[0] = g_shown.lap[0] = '\0';
        g_shown.damage[0] = '\0';
        g_shown.race_on = on;
        if (on) {
            small(84, 13, 1, VRX_HUD_GOLD_2, "LAP");
            changed(83, 102, 12, 9);
        }
    }
    if (!on) {
        return;
    }
    set_place(race->place, race->cars);
    if (race->laps == 0) {
        snprintf(text, sizeof text, "%d", race->lap % 1000);
    } else {
        snprintf(text, sizeof text, "%d/%d", race->lap % 100,
                 race->laps % 100);
    }
    set_number(&g_lap, VRX_HUD_FONT_LAP, g_shown.lap, text);
    text[0] = '\0';
    if (race->damage >= 0) {
        int color = race->damage >= 50 ? VRX_HUD_RED
                    : race->damage > 0 ? VRX_HUD_GOLD_2 : VRX_HUD_WHITE;

        snprintf(text, sizeof text, "DAMAGE %d%%",
                 race->damage > 100 ? 100 : race->damage);
        if (color != g_shown.damage_color) {
            g_shown.damage[0] = '\0';
            g_shown.damage_color = color;
        }
    }
    set_small(DAMAGE_X, DAMAGE_Y, DAMAGE_CELLS, g_shown.damage_color,
              g_shown.damage, text);
}
