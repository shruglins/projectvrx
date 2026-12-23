/* Pre-race menus (D-MENU-1..3). See vrx_menu.h. */

#include "graphics/vrx_menu.h"

#include <stddef.h>
#include <string.h>

#include "core/vrx_sim.h"
#include "graphics/vrx_car_models.h"
#include "graphics/vrx_font.h"
#include "graphics/vrx_menu_build.h"
#include "graphics/vrx_night.h"
#include "graphics/vrx_palette.h"
#include "graphics/vrx_scene.h"
#include "math/fx_trig.h"
#include "world/vrx_circuits.h"

/* Cars face the camera three quarters from the front, nose to the left,
 * where vrx_light_dir lights the front and the side. */
#define CAR_YAW        VRX_MENU_CAR_YAW
#define CAR_SPIN       VRX_MENU_CAR_SPIN
#define CAMERA_RISE    ((fx_turn)3300)  /* about 18 degrees down */
#define CAR_SIZE       ((fx32)(46 * 65536 / 10)) /* m across in the square */

static const char *const g_main_label[VRX_MENU_MAIN_ITEMS] = {
    "ARCADE", "TIME TRIAL", "2 PLAYERS", "CAREER", "RECORDS", "OPTIONS"
};

void vrx_menu_init(vrx_menu *menu, int car, int circuit)
{
    memset(menu, 0, sizeof *menu);
    menu->screen = VRX_MENU_MAIN;
    menu->cursor = VRX_MENU_ARCADE;
    menu->car = car >= 0 && car < VRX_CAR_MODEL_COUNT ? car : 0;
    menu->circuit =
        circuit >= 0 && circuit < VRX_CIRCUIT_COUNT ? circuit : 0;
}

void vrx_menu_set_weather(vrx_menu *menu, int weather)
{
    menu->weather = weather > 0 && weather < VRX_WEATHER_COUNT ? weather : 0;
}

void vrx_menu_set_reversed(vrx_menu *menu, int on)
{
    menu->can_reverse = 1;
    menu->reversed = on != 0;
}

void vrx_menu_set_time_trial(vrx_menu *menu, int on)
{
    menu->time_trial_works = on != 0;
}

const char *vrx_menu_mode_label(const vrx_menu *menu)
{
    return g_main_label[menu->time_trial    ? VRX_MENU_TIME_TRIAL
                        : menu->two_players ? VRX_MENU_TWO_PLAYERS
                                            : VRX_MENU_ARCADE];
}

int vrx_menu_slot_car(int slot)
{
    return slot >= 0 && slot < VRX_CAR_MODEL_COUNT ? slot : -1;
}

int vrx_menu_slot_circuit(int slot)
{
    return slot >= 0 && slot < VRX_CIRCUIT_COUNT ? slot : -1;
}

int vrx_menu_enabled(int screen, int index)
{
    switch (screen) {
    case VRX_MENU_MAIN:
        return index == VRX_MENU_ARCADE;
    case VRX_MENU_CAR:
        return vrx_menu_slot_car(index) >= 0;
    case VRX_MENU_CIRCUIT:
        return vrx_menu_slot_circuit(index) >= 0;
    case VRX_MENU_TIME:
        return index >= 0 && index < VRX_MENU_TIMES;
    default:
        return 0;
    }
}

/* Items of the main, car, circuit and time screens. */
static const int g_item_count[VRX_MENU_START] = {
    VRX_MENU_MAIN_ITEMS, VRX_MENU_CAR_SLOTS, VRX_MENU_SLOTS, VRX_MENU_TIMES
};

/* Enabled, and on the circuit screen raceable by the picked car (buggy-5,
 * D-BUG-5: circuits the car cannot race are greyed out). */
static int can_pick(const vrx_menu *menu, int screen, int index)
{
    if (screen == VRX_MENU_MAIN && index == VRX_MENU_TIME_TRIAL) {
        return menu->time_trial_works; /* D-GHO-1 */
    }
    if (screen == VRX_MENU_MAIN && index == VRX_MENU_CAREER) {
        return menu->career != NULL; /* D-CRR-4 */
    }
    if (screen == VRX_MENU_MAIN && index == VRX_MENU_RECORDS) {
        return menu->records != NULL; /* D-REC-3 */
    }
    if (screen == VRX_MENU_MAIN && index == VRX_MENU_TWO_PLAYERS) {
        return menu->two_works; /* D-TWO-2 */
    }
    if (screen == VRX_MENU_MAIN && index == VRX_MENU_OPTIONS) {
        return menu->options != NULL; /* D-OPT-1 */
    }
    return vrx_menu_enabled(screen, index) &&
           (screen != VRX_MENU_CIRCUIT ||
            (vrx_circuit_allows_car(vrx_menu_slot_circuit(index),
                                    menu->car) &&
             (!menu->two_players ||
              vrx_circuit_allows_car(vrx_menu_slot_circuit(index),
                                     menu->car2))));
}

/* The next enabled item from the cursor in direction `step` (+1 or -1),
 * or the cursor itself when there is none. No wrap round. */
static int next_enabled(const vrx_menu *menu, int screen, int cursor,
                        int step)
{
    int count = screen >= 0 && screen < VRX_MENU_START ? g_item_count[screen] : 0;
    int i;

    for (i = cursor + step; i >= 0 && i < count; i += step) {
        if (can_pick(menu, screen, i)) {
            return i;
        }
    }
    return cursor;
}

/* The circuit screen's square in the row above (step -1) or below (+1):
 * the same column, or the nearest one to its left that can be picked, then
 * to its right; the cursor itself when that row has none (D-ASP-3). */
static int other_row(const vrx_menu *menu, int cursor, int step)
{
    int row = cursor / VRX_MENU_COLUMNS + step, col, k;

    if (row < 0 || row * VRX_MENU_COLUMNS >= VRX_MENU_SLOTS) {
        return cursor;
    }
    col = cursor % VRX_MENU_COLUMNS;
    for (k = 0; k < VRX_MENU_COLUMNS; k++) {
        int c = k <= col ? col - k : k;
        int i = row * VRX_MENU_COLUMNS + c;

        if (i < VRX_MENU_SLOTS && can_pick(menu, VRX_MENU_CIRCUIT, i)) {
            return i;
        }
    }
    return cursor;
}

void vrx_menu_go(vrx_menu *menu, int screen, int cursor)
{
    menu->screen = screen;
    menu->cursor = cursor;
    menu->changes++;
}

int vrx_menu_update(vrx_menu *menu, const vrx_menu_input *in)
{
    int step = 0;

    menu->frames++;
    menu->clock++;
    if (in->up || in->down || in->left || in->right || in->confirm ||
        in->back) {
        menu->chance = (menu->chance ^ menu->clock) * 16777619u;
    }
    menu->accepted = 0;
    if (menu->screen == VRX_MENU_START) {
        return 1;
    }
    if (menu->screen == VRX_MENU_RECORDS_LIST ||
        menu->screen == VRX_MENU_NAME) {
        vrx_menu_records_update(menu, in);
        return 0;
    }
    if (menu->screen == VRX_MENU_CAR_2 ||
        menu->screen == VRX_MENU_TWO_RESULT) {
        return vrx_menu_two_update(menu, in);
    }
    if (menu->screen > VRX_MENU_START) {
        return vrx_menu_career_update(menu, in);
    }
    if (menu->screen == VRX_MENU_MAIN) {
        step = in->down ? 1 : in->up ? -1 : 0;
    } else {
        step = in->right ? 1 : in->left ? -1 : 0;
    }
    if (in->reverse && menu->can_reverse && menu->screen == VRX_MENU_CIRCUIT) {
        menu->reversed = !menu->reversed;
        menu->accepted = 1;
        menu->changes++; /* other words */
    }
    if (step != 0 ||
        (menu->screen == VRX_MENU_CIRCUIT && (in->up || in->down))) {
        int to = step != 0
                     ? next_enabled(menu, menu->screen, menu->cursor, step)
                     : other_row(menu, menu->cursor, in->down ? 1 : -1);

        if (to != menu->cursor) {
            vrx_menu_go(menu, menu->screen, to);
            menu->frames = 0; /* the newly selected car starts turning */
        }
    }
    if (in->confirm && can_pick(menu, menu->screen, menu->cursor)) {
        menu->accepted = 1;
        switch (menu->screen) {
        case VRX_MENU_MAIN:
            menu->time_trial = menu->cursor == VRX_MENU_TIME_TRIAL;
            menu->two_players = menu->cursor == VRX_MENU_TWO_PLAYERS;
            if (menu->cursor == VRX_MENU_CAREER) {
                vrx_menu_career_enter(menu);
            } else if (menu->cursor == VRX_MENU_RECORDS) {
                vrx_menu_records_enter(menu);
            } else if (menu->cursor == VRX_MENU_OPTIONS) {
                vrx_menu_options_enter(menu);
            } else {
                vrx_menu_go(menu, VRX_MENU_CAR, menu->car);
            }
            break;
        case VRX_MENU_CAR:
            menu->car = vrx_menu_slot_car(menu->cursor);
            if (menu->two_players) {
                vrx_menu_go(menu, VRX_MENU_CAR_2, menu->car2);
                break;
            }
            vrx_menu_go(menu, VRX_MENU_CIRCUIT,
               can_pick(menu, VRX_MENU_CIRCUIT, menu->circuit)
                   ? menu->circuit
                   : next_enabled(menu, VRX_MENU_CIRCUIT, -1, 1));
            break;
        case VRX_MENU_CIRCUIT:
            menu->circuit = vrx_menu_slot_circuit(menu->cursor);
            if (vrx_night_circuit(menu->circuit)) {
                vrx_menu_go(menu, VRX_MENU_TIME, menu->night != 0);
                break;
            }
            menu->night = 0;
            vrx_menu_go(menu, VRX_MENU_WEATHER, menu->weather);
            break;
        case VRX_MENU_TIME:
            menu->night = menu->cursor;
            if (menu->night) { /* night races are dry (D-NGT-7) */
                vrx_menu_go(menu, VRX_MENU_START, 0);
                return 1;
            }
            vrx_menu_go(menu, VRX_MENU_WEATHER, menu->weather);
            break;
        default:
            break;
        }
        menu->frames = 0;
    } else if (in->back) {
        if (menu->screen == VRX_MENU_CAR) {
            vrx_menu_go(menu, VRX_MENU_MAIN,
                        menu->time_trial    ? VRX_MENU_TIME_TRIAL
                        : menu->two_players ? VRX_MENU_TWO_PLAYERS
                                            : VRX_MENU_ARCADE);
        } else if (menu->screen == VRX_MENU_CIRCUIT) {
            if (menu->two_players) {
                vrx_menu_go(menu, VRX_MENU_CAR_2, menu->car2);
            } else {
                vrx_menu_go(menu, VRX_MENU_CAR, menu->car);
            }
        } else if (menu->screen == VRX_MENU_TIME) {
            vrx_menu_go(menu, VRX_MENU_CIRCUIT, menu->circuit);
        }
        menu->frames = 0;
    }
    return 0;
}

/* ---- Layout ------------------------------------------------------------ */

typedef vrx_menu_builder builder;

vrx_menu_draw *vrx_menu_add(vrx_menu_builder *b, int kind, int color, int x,
                            int y, int w, int h)
{
    vrx_menu_draw *d;

    if (b->count >= VRX_MENU_MAX_DRAW) {
        return NULL;
    }
    d = &b->out[b->count++];
    memset(d, 0, sizeof *d);
    d->kind = (uint8_t)kind;
    d->color = (uint8_t)color;
    d->x = (int16_t)x;
    d->y = (int16_t)y;
    d->w = (int16_t)w;
    d->h = (int16_t)h;
    return d;
}

int vrx_menu_text_width(const char *text, int scale)
{
    int n = (int)strlen(text);

    return n > 0 ? (n * VRX_FONT_CELL_W - 1) * scale : 0;
}

void vrx_menu_text(vrx_menu_builder *b, int cx, int y, int scale, int color,
                   const char *s)
{
    vrx_menu_draw *d =
        vrx_menu_add(b, VRX_MENU_TEXT, color, cx - vrx_menu_text_width(s, scale) / 2, y,
            vrx_menu_text_width(s, scale), 7 * scale);

    if (d != NULL) {
        d->scale = (uint8_t)scale;
        d->text = s;
    }
}

void vrx_menu_frame(vrx_menu_builder *b, int color, int x, int y, int w,
                    int h, int thick)
{
    vrx_menu_draw *d = vrx_menu_add(b, VRX_MENU_FRAME, color, x, y, w, h);

    if (d != NULL) {
        d->thick = (uint8_t)thick;
    }
}

/* Upper case names of the circuits for the squares. */
static const char *const g_circuit_label[VRX_CIRCUIT_COUNT] = {
    "TEST CIRCUIT", "OFF-ROAD 8", "SIDEWINDER", "MAPLE VALLEY",
    "TRIAL MOUNTAIN", "BIG DUKES"
};

const char *vrx_menu_circuit_label(int circuit)
{
    return circuit >= 0 && circuit < VRX_CIRCUIT_COUNT
               ? g_circuit_label[circuit]
               : "";
}

const char *vrx_menu_course_label(int circuit, int reversed)
{
    static const char *const label[VRX_CIRCUIT_COUNT] = {
        "TEST CIRCUIT REVERSED", "OFF-ROAD 8 REVERSED",
        "SIDEWINDER REVERSED", "MAPLE VALLEY REVERSED",
        "TRIAL MOUNTAIN REVERSED", "BIG DUKES REVERSED"
    };

    return reversed && circuit >= 0 && circuit < VRX_CIRCUIT_COUNT
               ? label[circuit] : vrx_menu_circuit_label(circuit);
}

static void layout_main(const vrx_menu *menu, builder *b, int w, int h,
                        int u)
{
    static const char title[] = "PROJECT VRX";
    int tw = vrx_menu_text_width(title, 3 * u);
    int bw = w * 2 / 5, bh = 7 * 2 * u + 8 * u;
    /* Between the title and the keys, closer together when there are many. */
    int top = h * 16 / 100 + 34 * u, room = h - 20 * u - top;
    int pitch = room / VRX_MENU_MAIN_ITEMS < bh + 6 * u
                    ? room / VRX_MENU_MAIN_ITEMS
                    : bh + 6 * u;
    int i;

    if (bh > pitch - 3 * u) {
        bh = pitch - 3 * u;
    }
    top += (room - VRX_MENU_MAIN_ITEMS * pitch) / 2;

    vrx_menu_text(b, w / 2, h * 16 / 100, 3 * u, VRX_COLOR_MENU_TEXT, title);
    vrx_menu_add(b, VRX_MENU_FILL, VRX_COLOR_MENU_YELLOW, (w - tw) / 2,
        h * 16 / 100 + 7 * 3 * u + 3 * u, tw, 2 * u);
    for (i = 0; i < VRX_MENU_MAIN_ITEMS; i++) {
        int y = top + i * pitch;

        int selected = i == menu->cursor;
        int enabled = can_pick(menu, VRX_MENU_MAIN, i);

        vrx_menu_add(b, VRX_MENU_FILL, VRX_COLOR_MENU_PANEL, (w - bw) / 2, y, bw, bh);
        vrx_menu_frame(b, selected ? VRX_COLOR_MENU_YELLOW : VRX_COLOR_MENU_BLACK,
              (w - bw) / 2, y, bw, bh, 2 * u);
        vrx_menu_text(b, w / 2, y + (bh - 14 * u) / 2, 2 * u,
             selected  ? VRX_COLOR_MENU_YELLOW
             : enabled ? VRX_COLOR_MENU_TEXT
                       : VRX_COLOR_MENU_DIM,
             g_main_label[i]);
    }
    vrx_menu_text(b, w / 2, h - 16 * u, u, VRX_COLOR_MENU_DIM,
         "A / ENTER: SELECT");
}

/* The car screen (four squares in a row, buggy-5) and the circuit screen
 * (rows of three, D-ASP-3). */
static void layout_slots(const vrx_menu *menu, builder *b, int w, int h,
                         int u)
{
    int gap = w / 24;
    int car_screen = menu->screen == VRX_MENU_CAR ||
                     menu->screen == VRX_MENU_CAR_2;
    int n = car_screen ? VRX_MENU_CAR_SLOTS : VRX_MENU_SLOTS;
    int columns = car_screen ? n : VRX_MENU_COLUMNS;
    int side = (w - (columns + 1) * gap) / columns;
    int top = car_screen ? h * 28 / 100 : h * 19 / 100;
    int most = car_screen ? h * 2 / 5 : h * 27 / 100;
    int thick, pitch, i;

    if (side > most) {
        side = most;
    }
    thick = side / 32 < 2 ? 2 : side / 32;
    /* The circuits stand further apart: their names are wider than they. */
    pitch = car_screen ? side + gap : (w - gap) / columns;
    vrx_menu_text(b, w / 2, h * 10 / 100, 2 * u, VRX_COLOR_MENU_TEXT,
         car_screen       ? "SELECT CAR"
         : menu->reversed ? "SELECT REVERSED CIRCUIT"
                          : "SELECT CIRCUIT");
    vrx_menu_text(b, w / 2, h * 10 / 100 - 10 * u, u, VRX_COLOR_MENU_DIM,
         !menu->two_players || !car_screen ? vrx_menu_mode_label(menu)
         : menu->screen == VRX_MENU_CAR    ? "PLAYER 1"
                                           : "PLAYER 2");
    for (i = 0; i < n; i++) {
        int row = i / columns;
        int in_row = n - row * columns < columns ? n - row * columns
                                                 : columns;
        int x = (w - (in_row - 1) * pitch - side) / 2 +
                (i % columns) * pitch;
        int y0 = top + row * (side + 18 * u);
        int selected = i == menu->cursor;
        /* buggy-5 (D-BUG-5): a circuit the picked car cannot race */
        int grey = !car_screen && !can_pick(menu, VRX_MENU_CIRCUIT, i);
        int color = selected ? VRX_COLOR_MENU_YELLOW : VRX_COLOR_MENU_BLACK;
        int inner = side - 2 * thick;
        vrx_menu_draw *d;

        vrx_menu_add(b, VRX_MENU_FILL, VRX_COLOR_MENU_PANEL, x, y0, side, side);
        if (car_screen && vrx_menu_slot_car(i) >= 0) {
            d = vrx_menu_add(b, VRX_MENU_CAR_VIEW, VRX_COLOR_CAR, x + thick,
                    y0 + thick, inner, inner);
            if (d != NULL) {
                d->id = (int16_t)vrx_menu_slot_car(i);
                d->yaw = (fx_turn)(CAR_YAW +
                                   (selected ? (fx_turn)(menu->frames *
                                                         CAR_SPIN)
                                             : 0));
            }
            vrx_menu_text(b, x + side / 2, y0 + side + 5 * u, u,
                 selected ? VRX_COLOR_MENU_YELLOW : VRX_COLOR_MENU_TEXT,
                 vrx_car_model_name(i));
        } else if (!car_screen && vrx_menu_slot_circuit(i) >= 0) {
            d = vrx_menu_add(b, VRX_MENU_TRACK,
                    grey ? VRX_COLOR_MENU_DIM : VRX_COLOR_MENU_TRACK,
                    x + thick + side / 8, y0 + thick + side / 8,
                    inner - side / 4, inner - side / 4);
            if (d != NULL) {
                d->id = (int16_t)vrx_menu_slot_circuit(i);
                d->thick = (uint8_t)(u < 2 ? 2 : u + 1);
            }
            vrx_menu_text(b, x + side / 2, y0 + side + 5 * u, u,
                 selected ? VRX_COLOR_MENU_YELLOW
                 : grey   ? VRX_COLOR_MENU_DIM
                          : VRX_COLOR_MENU_TEXT,
                 g_circuit_label[i]);
        }
        vrx_menu_frame(b, color, x, y0, side, side, thick);
    }
    if (!car_screen && menu->can_reverse) {
        vrx_menu_text(b, w / 2, h - 27 * u, u, VRX_COLOR_MENU_DIM,
                      menu->reversed ? "X / R: RACE FORWARDS"
                                     : "X / R: RACE REVERSED");
    }
    vrx_menu_text(b, w / 2, h - 16 * u, u, VRX_COLOR_MENU_DIM,
         "A / ENTER: SELECT    B / BACKSPACE: BACK");
}

/* Day or night: the circuit under each sky (D-NGT-5). */
static void layout_time(const vrx_menu *menu, builder *b, int w, int h,
                        int u)
{
    static const char *const label[VRX_MENU_TIMES] = { "DAY", "NIGHT" };
    static const uint8_t star[][2] = { { 12, 18 }, { 27, 8 },  { 45, 14 },
                                       { 63, 6 },  { 78, 20 }, { 90, 10 } };
    int side = h * 2 / 5, gap = w / 10, top = h * 28 / 100;
    int thick = side / 32 < 2 ? 2 : side / 32;
    int inner = side - 2 * thick, sky = inner / 3, i, k;

    vrx_menu_text(b, w / 2, h * 10 / 100, 2 * u, VRX_COLOR_MENU_TEXT,
                  "SELECT TIME");
    vrx_menu_text(b, w / 2, h * 10 / 100 - 10 * u, u, VRX_COLOR_MENU_DIM,
                  vrx_menu_course_label(menu->circuit, menu->reversed));
    for (i = 0; i < VRX_MENU_TIMES; i++) {
        int x = (w - gap) / 2 - side + i * (side + gap);
        int color = i == menu->cursor ? VRX_COLOR_MENU_YELLOW
                                      : VRX_COLOR_MENU_BLACK;
        vrx_menu_draw *d;

        vrx_menu_add(b, VRX_MENU_FILL,
                     i == 0 ? VRX_COLOR_SKY : VRX_COLOR_NIGHT_SKY, x + thick,
                     top + thick, inner, sky);
        vrx_menu_add(b, VRX_MENU_FILL,
                     i == 0 ? VRX_COLOR_GROUND : VRX_COLOR_MENU_BLACK,
                     x + thick, top + thick + sky, inner, inner - sky);
        for (k = 0; i == 1 && k < (int)(sizeof star / sizeof star[0]); k++) {
            vrx_menu_add(b, VRX_MENU_FILL, VRX_COLOR_STAR,
                         x + thick + inner * star[k][0] / 100,
                         top + thick + inner * star[k][1] / 100, u, u);
        }
        d = vrx_menu_add(b, VRX_MENU_TRACK, VRX_COLOR_MENU_TRACK,
                         x + thick + side / 8, top + thick + side / 8,
                         inner - side / 4, inner - side / 4);
        if (d != NULL) {
            d->id = (int16_t)menu->circuit;
            d->thick = (uint8_t)(u < 2 ? 2 : u + 1);
        }
        vrx_menu_frame(b, color, x, top, side, side, thick);
        vrx_menu_text(b, x + side / 2, top + side + 6 * u, 2 * u,
                      i == menu->cursor ? VRX_COLOR_MENU_YELLOW
                                        : VRX_COLOR_MENU_TEXT,
                      label[i]);
    }
    vrx_menu_text(b, w / 2, h - 16 * u, u, VRX_COLOR_MENU_DIM,
                  "A / ENTER: SELECT    B / BACKSPACE: BACK");
}

int vrx_menu_layout(vrx_menu *menu, int width, int height,
                    vrx_menu_draw *out)
{
    builder b = { out, 0 };
    int u = height / 240 < 1 ? 1 : height / 240;

    vrx_menu_add(&b, VRX_MENU_FILL, VRX_COLOR_MENU_BG, 0, 0, width, height);
    switch (menu->screen) {
    case VRX_MENU_MAIN:
        layout_main(menu, &b, width, height, u);
        break;
    case VRX_MENU_CAR:
    case VRX_MENU_CAR_2:
    case VRX_MENU_CIRCUIT:
        layout_slots(menu, &b, width, height, u);
        break;
    case VRX_MENU_TIME:
        layout_time(menu, &b, width, height, u);
        break;
    case VRX_MENU_RECORDS_LIST:
    case VRX_MENU_NAME:
        vrx_menu_records_layout(menu, &b, width, height, u);
        break;
    case VRX_MENU_TWO_RESULT:
        vrx_menu_two_layout(menu, &b, width, height, u);
        break;
    default:
        if (menu->screen > VRX_MENU_START) {
            vrx_menu_career_layout(menu, &b, width, height, u);
        }
        break;
    }
    return b.count;
}

/* ---- Track line -------------------------------------------------------- */

/* Catmull-Rom point between p1 and p2 at t = k / VRX_MENU_TRACK_STEPS. */
static int64_t catmull(int64_t p0, int64_t p1, int64_t p2, int64_t p3, int k)
{
    const int64_t n = VRX_MENU_TRACK_STEPS;
    int64_t t = k, t2 = t * k, t3 = t2 * k;

    return (2 * p1 * n * n * n + (p2 - p0) * t * n * n +
            (2 * p0 - 5 * p1 + 4 * p2 - p3) * t2 * n +
            (3 * p1 - p0 - 3 * p2 + p3) * t3) /
           (2 * n * n * n);
}

int vrx_menu_track_line(int circuit, int x, int y, int w, int h,
                        int16_t (*out)[2], int max)
{
    static int32_t pts[VRX_MENU_MAX_TRACK_POINTS][2];
    const vrx_circuit *c = vrx_circuit_get(circuit);
    int64_t min_x, max_x, min_z, max_z, dx, dz, num, den;
    int n, i, k, step, count = 0;

    if (c == NULL || c->cp_count < 3 || max < 2) {
        return 0;
    }
    n = c->cp_count;
    step = n > VRX_MENU_TRACK_LONG ? VRX_MENU_TRACK_STEPS : 1;
    for (i = 0; i < n && count < VRX_MENU_MAX_TRACK_POINTS - 1; i++) {
        const vrx_track_cp *p0 = &c->cps[(i + n - 1) % n];
        const vrx_track_cp *p1 = &c->cps[i];
        const vrx_track_cp *p2 = &c->cps[(i + 1) % n];
        const vrx_track_cp *p3 = &c->cps[(i + 2) % n];

        for (k = 0; k < VRX_MENU_TRACK_STEPS &&
                    count < VRX_MENU_MAX_TRACK_POINTS - 1;
             k += step) {
            pts[count][0] = (int32_t)catmull(p0->pos[0], p1->pos[0],
                                             p2->pos[0], p3->pos[0], k);
            pts[count][1] = (int32_t)catmull(p0->pos[2], p1->pos[2],
                                             p2->pos[2], p3->pos[2], k);
            count++;
        }
    }
    pts[count][0] = pts[0][0];
    pts[count][1] = pts[0][1];
    count++;

    min_x = max_x = pts[0][0];
    min_z = max_z = pts[0][1];
    for (i = 1; i < count; i++) {
        min_x = pts[i][0] < min_x ? pts[i][0] : min_x;
        max_x = pts[i][0] > max_x ? pts[i][0] : max_x;
        min_z = pts[i][1] < min_z ? pts[i][1] : min_z;
        max_z = pts[i][1] > max_z ? pts[i][1] : max_z;
    }
    dx = max_x - min_x > 0 ? max_x - min_x : 1;
    dz = max_z - min_z > 0 ? max_z - min_z : 1;
    /* One scale for both axes: the tighter of width and height. */
    if ((int64_t)w * dz <= (int64_t)h * dx) {
        num = w;
        den = dx;
    } else {
        num = h;
        den = dz;
    }
    if (count > max) {
        count = max;
    }
    for (i = 0; i < count; i++) {
        /* Forward (+Z) is up on the screen, +X to the right. */
        out[i][0] = (int16_t)(x + (w - dx * num / den) / 2 +
                              (pts[i][0] - min_x) * num / den);
        out[i][1] = (int16_t)(y + (h - dz * num / den) / 2 +
                              (max_z - pts[i][1]) * num / den);
    }
    return count;
}

/* ---- Car views --------------------------------------------------------- */

void vrx_menu_car_scene(vrx_render_scene *scene, int car, fx_turn yaw,
                        int focal, int box)
{
    static vrx_sim_state rest[VRX_CAR_MODEL_COUNT];
    static int have_rest[VRX_CAR_MODEL_COUNT];
    int k = car >= 0 && car < VRX_CAR_MODEL_COUNT ? car : 0;
    fx32 dist, cy;

    if (!have_rest[k]) {
        /* standing at rest, suspension settled, its own ride height
         * (buggy-5) */
        vrx_sim_reset_car(&rest[k], k);
        have_rest[k] = 1;
    }
    memset(scene, 0, sizeof *scene);
    vrx_scene_set_car(scene, &rest[k]);
    scene->car_position[0] = VRX_ZERO;
    scene->car_position[2] = VRX_ZERO;
    scene->car_yaw = yaw;
    scene->car_steer = VRX_ZERO;
    scene->car_model = car;
    scene->flat_shading = 1;
    if (box < 1) {
        box = 1;
    }
    /* Camera ahead of the origin (-Z) and above, looking at the car. */
    dist = (fx32)((int64_t)CAR_SIZE * focal / box);
    cy = scene->car_position[1];
    scene->camera_follow = 0;
    scene->camera_look_at = 1;
    scene->camera_position[0] = VRX_ZERO;
    scene->camera_position[1] = cy + fx32_mul(dist, fx_sin(CAMERA_RISE));
    scene->camera_position[2] = -fx32_mul(dist, fx_cos(CAMERA_RISE));
    scene->camera_target[0] = VRX_ZERO;
    scene->camera_target[1] = cy;
    scene->camera_target[2] = VRX_ZERO;
}
