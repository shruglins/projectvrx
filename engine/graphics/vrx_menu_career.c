/* The career mode screens (D-CRR-4), the arcade's weather and race over
 * screens, and the options (D-OPT-1, D-OPT-4). See vrx_menu.h. */

#include <stddef.h>
#include <stdio.h>
#include <string.h>

#include "graphics/vrx_car_models.h"
#include "graphics/vrx_menu_build.h"
#include "graphics/vrx_night.h"
#include "graphics/vrx_palette.h"

/* Rows of the hub. */
enum {
    HUB_RACE = 0,
    HUB_UPGRADE, /* one per vrx_career_area */
    HUB_REPAIR = HUB_UPGRADE + VRX_CAREER_AREAS, /* with car damage only */
    HUB_STANDINGS,
    HUB_ROWS
};

/* Items of the screen after an arcade race. */
enum { OVER_AGAIN = 0, OVER_REPLAY, OVER_MENU, OVER_ITEMS };

/* Items of the options. */
enum {
    OPTION_HIGH_RES = 0, OPTION_MANUAL, OPTION_CONTROLS, OPTION_BACK, OPTION_ITEMS
};

static const char *const g_area_label[VRX_CAREER_AREAS] = {
    "MAX SPEED", "ACCELERATION", "TYRE GRIP", "BRAKES"
};

/* ---- Update ------------------------------------------------------------ */

void vrx_menu_set_career(vrx_menu *menu, vrx_career *career)
{
    menu->career = career;
}

void vrx_menu_set_options(vrx_menu *menu, vrx_options *options,
                          int saturn)
{
    menu->options = options;
    menu->saturn = saturn;
}

void vrx_menu_options_enter(vrx_menu *menu)
{
    /* On the first one that can be changed here. */
    vrx_menu_go(menu, VRX_MENU_OPTIONS_LIST,
                !menu->saturn && menu->manual_works
                    ? OPTION_MANUAL
                    : OPTION_HIGH_RES);
}

void vrx_menu_set_transmission(vrx_menu *menu, int works)
{
    menu->manual_works = works;
}

/* The hub, with the next race as the menu's car and circuit. */
static void open_hub(vrx_menu *menu)
{
    menu->car = menu->career->car;
    menu->circuit =
        vrx_career_circuit(menu->career->category, menu->career->races);
    vrx_menu_go(menu, VRX_MENU_CAREER_HUB, HUB_RACE);
}

void vrx_menu_career_enter(vrx_menu *menu)
{
    vrx_menu_go(menu, menu->career->active ? VRX_MENU_CAREER_OPEN
                                           : VRX_MENU_CAREER_CATEGORY, 0);
}

void vrx_menu_career_result(vrx_menu *menu)
{
    vrx_menu_go(menu, VRX_MENU_CAREER_RESULT, 0);
}

void vrx_menu_race_over(vrx_menu *menu, int place, int cars)
{
    menu->place = (uint8_t)place;
    menu->cars = (uint8_t)cars;
    vrx_menu_go(menu, VRX_MENU_RACE_OVER, OVER_AGAIN);
}

void vrx_menu_set_replay(vrx_menu *menu, int on)
{
    menu->has_replay = on != 0;
    menu->changes++;
}

static int item_count(const vrx_menu *menu)
{
    switch (menu->screen) {
    case VRX_MENU_CAREER_OPEN:
    case VRX_MENU_CAREER_CATEGORY:
    case VRX_MENU_CAREER_DAMAGE:
        return 2;
    case VRX_MENU_CAREER_CAR:
        return VRX_CAR_SALOON_COUNT;
    case VRX_MENU_CAREER_HUB:
        return HUB_ROWS;
    case VRX_MENU_CAREER_RESULT:
        return 1 + menu->has_replay; /* CONTINUE, WATCH REPLAY */
    case VRX_MENU_RACE_OVER:
        return OVER_ITEMS;
    case VRX_MENU_WEATHER:
        return VRX_WEATHER_COUNT;
    case VRX_MENU_OPTIONS_LIST:
        return OPTION_ITEMS;
    default:
        return 1;
    }
}

static int row_shown(const vrx_menu *menu, int row)
{
    if (menu->screen == VRX_MENU_RACE_OVER) {
        return row != OVER_REPLAY || menu->has_replay;
    }
    return menu->screen != VRX_MENU_CAREER_HUB || row != HUB_REPAIR ||
           menu->career->damage_on;
}

/* The hub's confirm; 1 when the race starts. */
static int hub_confirm(vrx_menu *menu)
{
    vrx_career *c = menu->career;
    int bought;

    if (menu->cursor == HUB_RACE) {
        menu->accepted = 1;
        menu->career_race = 1;
        menu->night = 0; /* the career races by day */
        vrx_menu_go(menu, VRX_MENU_START, 0);
        return 1;
    }
    if (menu->cursor == HUB_STANDINGS) {
        menu->accepted = 1;
        vrx_menu_go(menu, VRX_MENU_CAREER_STANDINGS, 0);
        return 0;
    }
    bought = menu->cursor == HUB_REPAIR
                 ? vrx_career_repair(c)
                 : vrx_career_upgrade(c, menu->cursor - HUB_UPGRADE);
    if (bought) {
        menu->accepted = 1;
        menu->career_changes++;
        menu->changes++;
    }
    return 0;
}

/* The replay instead of a race; 1 like a race that starts. */
static int start_replay(vrx_menu *menu)
{
    menu->accepted = 1;
    menu->replay = 1;
    vrx_menu_go(menu, VRX_MENU_START, 0);
    return 1;
}

static int race_over_confirm(vrx_menu *menu)
{
    menu->accepted = 1;
    if (menu->cursor == OVER_REPLAY) {
        return start_replay(menu);
    }
    if (menu->cursor == OVER_AGAIN) {
        vrx_menu_go(menu, VRX_MENU_START, 0);
        return 1;
    }
    vrx_menu_go(menu, VRX_MENU_MAIN, VRX_MENU_ARCADE);
    return 0;
}

/* The setting under the cursor, or back. */
static void options_confirm(vrx_menu *menu)
{
    if (menu->cursor == OPTION_BACK) {
        menu->accepted = 1;
        vrx_menu_go(menu, VRX_MENU_MAIN, VRX_MENU_OPTIONS);
    } else if (menu->cursor == OPTION_CONTROLS) {
        menu->accepted = 1;
        vrx_menu_go(menu, VRX_MENU_CONTROLS, 0);
    } else if (menu->cursor == OPTION_MANUAL) {
        if (menu->manual_works) {
            menu->accepted = 1;
            menu->options->manual = !menu->options->manual;
            menu->option_changes++;
            menu->changes++; /* other words */
        }
    } else if (menu->saturn) {
        menu->accepted = 1;
        menu->options->high_res = !menu->options->high_res;
        menu->option_changes++;
        menu->changes++; /* other words */
    }
}

static int confirm(vrx_menu *menu)
{
    vrx_career *c = menu->career;

    if (menu->screen == VRX_MENU_CAREER_HUB) {
        return hub_confirm(menu);
    }
    if (menu->screen == VRX_MENU_RACE_OVER) {
        return race_over_confirm(menu);
    }
    if (menu->screen == VRX_MENU_OPTIONS_LIST) {
        options_confirm(menu);
        return 0;
    }
    if (menu->screen == VRX_MENU_CONTROLS) {
        menu->accepted = 1;
        vrx_menu_go(menu, VRX_MENU_OPTIONS_LIST, OPTION_CONTROLS);
        return 0;
    }
    if (menu->screen == VRX_MENU_WEATHER) {
        menu->accepted = 1;
        menu->weather = menu->cursor;
        vrx_menu_go(menu, VRX_MENU_START, 0);
        return 1;
    }
    if (menu->screen == VRX_MENU_CAREER_RESULT && menu->cursor == 1) {
        return start_replay(menu);
    }
    menu->accepted = 1;
    switch (menu->screen) {
    case VRX_MENU_CAREER_OPEN:
        if (menu->cursor == 1) {
            vrx_menu_go(menu, VRX_MENU_CAREER_CATEGORY, 0);
        } else if (vrx_career_finished(c)) {
            vrx_menu_go(menu, VRX_MENU_CAREER_END, 0);
        } else {
            open_hub(menu);
        }
        break;
    case VRX_MENU_CAREER_CATEGORY:
        menu->new_category = (uint8_t)menu->cursor;
        if (menu->cursor == VRX_CAREER_OFFROAD) {
            /* Only the buggy races off-road: nothing to pick. */
            menu->new_car = VRX_CAR_BUGGY;
            vrx_menu_go(menu, VRX_MENU_CAREER_DAMAGE, 0);
        } else {
            menu->new_car = 0;
            vrx_menu_go(menu, VRX_MENU_CAREER_CAR, 0);
        }
        break;
    case VRX_MENU_CAREER_CAR:
        menu->new_car = (uint8_t)menu->cursor;
        vrx_menu_go(menu, VRX_MENU_CAREER_DAMAGE, 0);
        break;
    case VRX_MENU_CAREER_DAMAGE:
        /* Only here is the old career replaced. */
        vrx_career_new(c, menu->new_category, menu->new_car, menu->cursor);
        vrx_career_set_weather_seed(c, menu->chance);
        menu->career_changes++;
        open_hub(menu);
        break;
    case VRX_MENU_CAREER_RESULT:
        if (vrx_career_finished(c)) {
            vrx_menu_go(menu, VRX_MENU_CAREER_END, 0);
        } else if (c->races % VRX_CAREER_RACES_A_YEAR == 0) {
            vrx_menu_go(menu, VRX_MENU_CAREER_YEAR, 0);
        } else {
            open_hub(menu);
        }
        break;
    case VRX_MENU_CAREER_END:
        vrx_menu_go(menu, VRX_MENU_MAIN, VRX_MENU_CAREER);
        break;
    default: /* standings, end of a year */
        open_hub(menu);
        break;
    }
    return 0;
}

static void back(vrx_menu *menu)
{
    switch (menu->screen) {
    case VRX_MENU_CAREER_CATEGORY:
        if (menu->career->active) {
            vrx_menu_go(menu, VRX_MENU_CAREER_OPEN, 1);
            break;
        }
        vrx_menu_go(menu, VRX_MENU_MAIN, VRX_MENU_CAREER);
        break;
    case VRX_MENU_CAREER_CAR:
        vrx_menu_go(menu, VRX_MENU_CAREER_CATEGORY, VRX_CAREER_ASPHALT);
        break;
    case VRX_MENU_CAREER_DAMAGE:
        if (menu->new_category == VRX_CAREER_OFFROAD) {
            vrx_menu_go(menu, VRX_MENU_CAREER_CATEGORY, VRX_CAREER_OFFROAD);
        } else {
            vrx_menu_go(menu, VRX_MENU_CAREER_CAR, menu->new_car);
        }
        break;
    case VRX_MENU_CAREER_STANDINGS:
        open_hub(menu);
        menu->cursor = HUB_STANDINGS;
        break;
    case VRX_MENU_CAREER_RESULT:
    case VRX_MENU_CAREER_YEAR:
        break; /* confirm goes on; nothing to go back to */
    case VRX_MENU_WEATHER:
        menu->weather = menu->cursor;
        if (vrx_night_circuit(menu->circuit)) {
            vrx_menu_go(menu, VRX_MENU_TIME, 0); /* day or night */
        } else {
            vrx_menu_go(menu, VRX_MENU_CIRCUIT, menu->circuit);
        }
        break;
    case VRX_MENU_RACE_OVER:
        vrx_menu_go(menu, VRX_MENU_MAIN, VRX_MENU_ARCADE);
        break;
    case VRX_MENU_OPTIONS_LIST:
        vrx_menu_go(menu, VRX_MENU_MAIN, VRX_MENU_OPTIONS);
        break;
    case VRX_MENU_CONTROLS:
        vrx_menu_go(menu, VRX_MENU_OPTIONS_LIST, OPTION_CONTROLS);
        break;
    default:
        vrx_menu_go(menu, VRX_MENU_MAIN, VRX_MENU_CAREER);
        break;
    }
}

int vrx_menu_career_update(vrx_menu *menu, const vrx_menu_input *in)
{
    int sideways = menu->screen == VRX_MENU_CAREER_CATEGORY ||
                   menu->screen == VRX_MENU_CAREER_CAR ||
                   menu->screen == VRX_MENU_CAREER_RESULT;
    int step = sideways ? in->right - in->left : in->down - in->up;
    int to = menu->cursor + step;

    if (!row_shown(menu, to)) {
        to += step;
    }
    if (to != menu->cursor && to >= 0 && to < item_count(menu)) {
        vrx_menu_go(menu, menu->screen, to);
        menu->frames = 0;
    }
    if (in->confirm ||
        (menu->screen == VRX_MENU_OPTIONS_LIST &&
         (menu->cursor == OPTION_HIGH_RES || menu->cursor == OPTION_MANUAL) &&
         (in->left || in->right))) {
        menu->frames = 0;
        return confirm(menu);
    }
    if (in->back) {
        menu->frames = 0;
        back(menu);
    }
    return 0;
}

/* ---- Layout ------------------------------------------------------------ */

typedef struct page {
    vrx_menu *menu;
    vrx_menu_builder *b;
    int w, h, u;
    int words; /* of menu->text used */
} page;

/* The next free piece of menu->text. */
static char *words(page *p)
{
    int n = (int)(sizeof p->menu->text / sizeof p->menu->text[0]);

    return p->menu->text[p->words < n - 1 ? p->words++ : n - 1];
}
#define WORDS_SIZE sizeof((vrx_menu *)0)->text[0]

static void text_left(page *p, int x, int y, int scale, int color,
                      const char *s)
{
    vrx_menu_text(p->b, x + vrx_menu_text_width(s, scale) / 2, y, scale,
                  color, s);
}

static void text_right(page *p, int x, int y, int scale, int color,
                       const char *s)
{
    int w = vrx_menu_text_width(s, scale);

    text_left(p, x - w, y, scale, color, s);
}

/* The small line on top, the title, and the keys at the bottom. */
static void heading(page *p, const char *small, const char *title,
                    const char *keys)
{
    int u = p->u;

    vrx_menu_text(p->b, p->w / 2, p->h * 5 / 100, u, VRX_COLOR_MENU_DIM,
                  small);
    vrx_menu_text(p->b, p->w / 2, p->h * 5 / 100 + 11 * u, 2 * u,
                  VRX_COLOR_MENU_TEXT, title);
    vrx_menu_text(p->b, p->w / 2, p->h - 16 * u, u, VRX_COLOR_MENU_DIM, keys);
}

#define KEYS_BOTH "A / ENTER: SELECT    B / BACKSPACE: BACK"
#define KEYS_GO   "A / ENTER: CONTINUE"
#define KEYS_BACK "B / BACKSPACE: BACK"

static const char *category_name(int category)
{
    return category == VRX_CAREER_OFFROAD ? "OFF-ROAD CAREER"
                                          : "ASPHALT CAREER";
}

/* Rows of choices with a line of explanation each, closer together when there
 * are many: they end above the keys. */
static void layout_list(page *p, int count, const char *const *label,
                        const char *const *note)
{
    int u = p->u, bw = p->w * 3 / 5, bh = 22 * u, x = (p->w - bw) / 2, i;
    int top = p->h * (count > 2 ? 20 : 34) / 100;
    int pitch = (p->h - 20 * u - top) / count;

    if (pitch > bh + 28 * u) {
        pitch = bh + 28 * u;
    }
    for (i = 0; i < count; i++) {
        int y = top + i * pitch;
        int color = i == p->menu->cursor ? VRX_COLOR_MENU_YELLOW
                                         : VRX_COLOR_MENU_TEXT;

        vrx_menu_add(p->b, VRX_MENU_FILL, VRX_COLOR_MENU_PANEL, x, y, bw, bh);
        vrx_menu_frame(p->b, i == p->menu->cursor ? VRX_COLOR_MENU_YELLOW
                                                  : VRX_COLOR_MENU_BLACK,
                       x, y, bw, bh, 2 * u);
        vrx_menu_text(p->b, p->w / 2, y + 4 * u, 2 * u, color, label[i]);
        vrx_menu_text(p->b, p->w / 2, y + bh + 5 * u, u, VRX_COLOR_MENU_DIM,
                      note[i]);
    }
}

/* The race controls (D-OPT-4): what pc_keys_poll, poll_keys (pc_split.c) and
 * pad_port read, and what the race loops do with it. A change there belongs
 * here too. */
typedef struct control {
    const char *key, *action;
} control;

static const control g_keyboard[] = {
    { "UP / W", "ACCELERATE" },
    { "DOWN / S", "BRAKE, REVERSE" },
    { "LEFT / A", "STEER LEFT" },
    { "RIGHT / D", "STEER RIGHT" },
    { "E / F", "GEAR UP / DOWN (MANUAL)" },
    { "B (HOLD)", "LOOK BACK" },
    { "V", "NEXT CAMERA" },
    { "ENTER", "PAUSE MENU" },
    { "R", "RESTART (ARCADE)" },
    { "M", "NEXT CAR (ARCADE)" },
    { "C", "NEXT CIRCUIT (ARCADE)" },
    { "F1", "DEBUG VIEW" },
    { "ESC / Q", "CLOSE THE GAME" },
    { "W A S D", "2 PLAYERS: PLAYER 1" },
    { "ARROWS", "2 PLAYERS: PLAYER 2" },
    { "O / L", "PLAYER 2 GEARS (MANUAL)" },
    { "RIGHT SHIFT (HOLD)", "PLAYER 2 LOOKS BACK" }
};

static const control g_pad[] = {
    { "LEFT / RIGHT", "STEER" },
    { "A / C", "ACCELERATE" },
    { "B", "BRAKE, REVERSE" },
    { "UP / DOWN", "GEAR UP / DOWN (MANUAL)" },
    { "X / Z / R (HOLD)", "LOOK BACK" },
    { "L", "NEXT CAMERA" },
    { "START", "PAUSE MENU" },
    { "Y", "NEXT CAR (ARCADE)" },
    { "L + Y", "NEXT CIRCUIT (ARCADE)" },
    { "L + X", "STAGE TIMES" },
    { "L + Z / R", "SELF-TEST (ARCADE)" },
    { "PAD 2", "PLAYER 2, SAME BUTTONS" }
};

static void layout_controls(page *p)
{
    const control *c = p->menu->saturn ? g_pad : g_keyboard;
    int n = (int)(p->menu->saturn ? sizeof g_pad / sizeof g_pad[0]
                                  : sizeof g_keyboard / sizeof g_keyboard[0]);
    int u = p->u, w = 272 * u, x = (p->w - w) / 2, y = p->h * 20 / 100, i;
    int row = (p->h - 20 * u - y - 9 * u) / n, h; /* ends above the keys */

    if (row > 12 * u) {
        row = 12 * u;
    }
    h = n * row + 9 * u;

    heading(p, "IN A RACE", "CONTROLS", KEYS_BACK);
    vrx_menu_add(p->b, VRX_MENU_FILL, VRX_COLOR_MENU_PANEL, x, y, w, h);
    vrx_menu_frame(p->b, VRX_COLOR_MENU_BLACK, x, y, w, h, 2 * u);
    for (i = 0; i < n; i++) {
        int ty = y + 7 * u + i * row;

        text_left(p, x + 10 * u, ty, u, VRX_COLOR_MENU_YELLOW, c[i].key);
        text_left(p, x + 124 * u, ty, u, VRX_COLOR_MENU_TEXT, c[i].action);
    }
}

static void track_view(page *p, int circuit, int color, int x, int y, int w,
                       int h)
{
    vrx_menu_draw *d = vrx_menu_add(p->b, VRX_MENU_TRACK, color, x, y, w, h);

    if (d != NULL) {
        d->id = (int16_t)circuit;
        d->thick = (uint8_t)(p->u < 2 ? 2 : p->u + 1);
    }
}

/* REVERSED over the track line, inside its square's top edge (D-REV-4). */
static void reversed_note(page *p, int reversed, int x, int y, int side)
{
    if (reversed) {
        vrx_menu_text(p->b, x + side / 2, y + 4 * p->u, p->u,
                      VRX_COLOR_MENU_YELLOW, "REVERSED");
    }
}

/* Two squares, each with the three circuits of a category. */
static void layout_category(page *p)
{
    static const char *const label[2] = { "ASPHALT", "OFF-ROAD" };
    int u = p->u, side = p->h * 45 / 100, gap = p->w / 12, i, k;
    int x0 = (p->w - 2 * side - gap) / 2, y = p->h * 27 / 100;

    for (i = 0; i < 2; i++) {
        int x = x0 + i * (side + gap), cell = side / 2;
        int selected = i == p->menu->cursor;

        vrx_menu_add(p->b, VRX_MENU_FILL, VRX_COLOR_MENU_PANEL, x, y, side,
                     side);
        for (k = 0; k < VRX_CAREER_CIRCUITS; k++) {
            int cx = k < 2 ? x + k * cell : x + cell / 2;

            track_view(p, vrx_career_circuit(i, k), VRX_COLOR_MENU_TRACK,
                       cx + cell / 6, y + (k / 2) * cell + cell / 6,
                       cell * 2 / 3, cell * 2 / 3);
        }
        vrx_menu_frame(p->b, selected ? VRX_COLOR_MENU_YELLOW
                                      : VRX_COLOR_MENU_BLACK,
                       x, y, side, side, 2 * u);
        vrx_menu_text(p->b, x + side / 2, y + side + 6 * u, 2 * u,
                      selected ? VRX_COLOR_MENU_YELLOW : VRX_COLOR_MENU_TEXT,
                      label[i]);
    }
}

static void layout_cars(page *p)
{
    int n = VRX_CAR_SALOON_COUNT, gap = p->w / 24, i;
    int side = (p->w - (n + 1) * gap) / n, x0, y = p->h * 30 / 100;

    if (side > p->h * 2 / 5) {
        side = p->h * 2 / 5;
    }
    x0 = (p->w - n * side - (n - 1) * gap) / 2;
    for (i = 0; i < n; i++) {
        int x = x0 + i * (side + gap), selected = i == p->menu->cursor;
        int thick = 2 * p->u, inner = side - 2 * thick;
        vrx_menu_draw *d;

        vrx_menu_add(p->b, VRX_MENU_FILL, VRX_COLOR_MENU_PANEL, x, y, side,
                     side);
        d = vrx_menu_add(p->b, VRX_MENU_CAR_VIEW, VRX_COLOR_CAR, x + thick,
                         y + thick, inner, inner);
        if (d != NULL) {
            d->id = (int16_t)i;
            d->yaw = (fx_turn)(VRX_MENU_CAR_YAW +
                               (selected ? p->menu->frames * VRX_MENU_CAR_SPIN
                                         : 0));
        }
        vrx_menu_frame(p->b, selected ? VRX_COLOR_MENU_YELLOW
                                      : VRX_COLOR_MENU_BLACK,
                       x, y, side, side, thick);
        vrx_menu_text(p->b, x + side / 2, y + side + 5 * p->u, p->u,
                      selected ? VRX_COLOR_MENU_YELLOW : VRX_COLOR_MENU_TEXT,
                      vrx_car_model_name(i));
    }
}

static int percent(fx32 x)
{
    return (int)(((int64_t)x * 100 + VRX_ONE - 1) >> 16); /* rounded up */
}

/* One row of the hub: a label, the levels as five boxes, the price. */
static void hub_row(page *p, int row, int x, int y, int w, int h)
{
    const vrx_career *c = p->menu->career;
    int u = p->u, selected = row == p->menu->cursor;
    int ink = selected ? VRX_COLOR_MENU_YELLOW : VRX_COLOR_MENU_TEXT;
    int ty = y + (h - 7 * u) / 2, cost = 0, area = row - HUB_UPGRADE, i;
    char *value;

    vrx_menu_add(p->b, VRX_MENU_FILL, VRX_COLOR_MENU_PANEL, x, y, w, h);
    vrx_menu_frame(p->b, selected ? VRX_COLOR_MENU_YELLOW
                                  : VRX_COLOR_MENU_BLACK,
                   x, y, w, h, 2 * u);
    if (row == HUB_RACE || row == HUB_STANDINGS) {
        text_left(p, x + 8 * u, ty, u, ink,
                  row == HUB_RACE ? "START RACE" : "STANDINGS");
        return;
    }
    value = words(p);
    if (row == HUB_REPAIR) {
        cost = vrx_career_repair_cost(c);
        text_left(p, x + 8 * u, ty, u, ink, "REPAIR");
        if (cost > 0) {
            snprintf(value, WORDS_SIZE, "DAMAGE %d%%  %d PTS",
                     percent(c->damage), cost);
        } else {
            snprintf(value, WORDS_SIZE, "NO DAMAGE");
        }
    } else {
        cost = vrx_career_upgrade_cost(c, area);
        text_left(p, x + 8 * u, ty, u, ink, g_area_label[area]);
        for (i = 0; i < VRX_TUNE_LEVELS; i++) {
            vrx_menu_add(p->b, VRX_MENU_FILL,
                         i < c->level[area] ? VRX_COLOR_MENU_YELLOW
                                            : VRX_COLOR_MENU_BLACK,
                         x + (84 + i * 10) * u, ty, 8 * u, 7 * u);
        }
        if (cost > 0) {
            snprintf(value, WORDS_SIZE, "%d PTS", cost);
        } else {
            snprintf(value, WORDS_SIZE, "MAX");
        }
    }
    text_right(p, x + w - 8 * u, ty, u,
               cost > 0 && cost <= c->points ? ink : VRX_COLOR_MENU_DIM,
               value);
}

static void layout_hub(page *p)
{
    const vrx_career *c = p->menu->career;
    int u = p->u, y = p->h * 20 / 100, side = p->w * 31 / 100;
    int x = p->w * 4 / 100, rx = p->w * 39 / 100, rw = p->w * 57 / 100;
    int circuit = vrx_career_circuit(c->category, c->races), row;
    int rows_y = y, weather;
    char *s = words(p);

    snprintf(s, WORDS_SIZE, "YEAR %d - RACE %d OF %d",
             c->races / VRX_CAREER_RACES_A_YEAR + 1,
             c->races % VRX_CAREER_RACES_A_YEAR + 1,
             VRX_CAREER_RACES_A_YEAR);
    heading(p, category_name(c->category), s, KEYS_BOTH);

    vrx_menu_add(p->b, VRX_MENU_FILL, VRX_COLOR_MENU_PANEL, x, y, side, side);
    track_view(p, circuit, VRX_COLOR_MENU_TRACK, x + side / 8, y + side / 8,
               side * 3 / 4, side * 3 / 4);
    vrx_menu_frame(p->b, VRX_COLOR_MENU_BLACK, x, y, side, side, 2 * u);
    reversed_note(p, vrx_career_reversed(c->races), x, y, side);
    vrx_menu_text(p->b, x + side / 2, y + side + 5 * u, u,
                  VRX_COLOR_MENU_TEXT, vrx_menu_circuit_label(circuit));
    weather = vrx_career_weather(c, c->races);
    vrx_menu_text(p->b, x + side / 2, y + side + 16 * u, u,
                  weather == VRX_WEATHER_DRY ? VRX_COLOR_MENU_DIM
                                             : VRX_COLOR_MENU_YELLOW,
                  vrx_weather_name(weather));
    s = words(p);
    snprintf(s, WORDS_SIZE, "%d POINTS", (int)c->points);
    vrx_menu_text(p->b, x + side / 2, y + side + 29 * u, 2 * u,
                  VRX_COLOR_MENU_YELLOW, s);

    for (row = 0; row < HUB_ROWS; row++) {
        if (row_shown(p->menu, row)) {
            hub_row(p, row, rx, rows_y, rw, 19 * u);
            rows_y += 21 * u;
        }
    }
}

/* Year whose table year_points is, from 1. */
static int table_year(const vrx_career *c)
{
    return c->races > 0 ? (c->races - 1) / VRX_CAREER_RACES_A_YEAR + 1 : 1;
}

/* Six lines of a table, the player's in yellow. The font is fixed width, so
 * a line is one string. `gained`: with the last race's points, in its
 * order; otherwise in the order of `points`, with the cars' upgrades. */
static void layout_table(page *p, const uint16_t *points, int gained, int y)
{
    const vrx_career *c = p->menu->career;
    uint8_t order[VRX_CAREER_CARS];
    int u = p->u, i, k, x;
    const char *head = gained ? "    DRIVER     RACE   YEAR"
                              : "    DRIVER   POINTS   UPGRADES";

    if (gained) {
        memcpy(order, c->last_order, sizeof order);
    } else {
        vrx_career_table(points, order);
    }
    x = (p->w - vrx_menu_text_width(head, u)) / 2;
    text_left(p, x, y, u, VRX_COLOR_MENU_DIM, head);
    for (i = 0; i < VRX_CAREER_CARS; i++) {
        int car = order[i], levels = 0;
        char *s = words(p);

        if (gained) {
            snprintf(s, WORDS_SIZE, "%d   %-9s %5d  %5d", i + 1,
                     vrx_career_driver(car), vrx_career_place_points(i + 1),
                     (int)points[car]);
        } else {
            uint8_t level[VRX_CAREER_AREAS];

            vrx_career_rival_levels(car, c->races, level);
            for (k = 0; k < VRX_CAREER_AREAS; k++) {
                levels += car == 0 ? c->level[k] : level[k];
            }
            snprintf(s, WORDS_SIZE, "%d   %-9s %5d   %5d/%d", i + 1,
                     vrx_career_driver(car), (int)points[car], levels,
                     VRX_CAREER_AREAS * VRX_TUNE_LEVELS);
        }
        text_left(p, x, y + (i + 1) * 14 * u, u,
                  car == 0 ? VRX_COLOR_MENU_YELLOW : VRX_COLOR_MENU_TEXT, s);
    }
}

/* A button with its label in the middle. */
static void button(page *p, int item, int x, int y, int w, int h, int scale,
                   const char *label)
{
    int color = item == p->menu->cursor ? VRX_COLOR_MENU_YELLOW
                                        : VRX_COLOR_MENU_TEXT;

    vrx_menu_add(p->b, VRX_MENU_FILL, VRX_COLOR_MENU_PANEL, x, y, w, h);
    vrx_menu_frame(p->b, item == p->menu->cursor ? VRX_COLOR_MENU_YELLOW
                                                 : VRX_COLOR_MENU_BLACK,
                   x, y, w, h, 2 * p->u);
    vrx_menu_text(p->b, x + w / 2, y + (h - 7 * scale) / 2, scale, color,
                  label);
}

static void layout_race_over(page *p)
{
    static const char *const label[OVER_ITEMS] = { "RACE AGAIN",
                                                   "WATCH REPLAY",
                                                   "MAIN MENU" };
    int u = p->u, bw = p->w * 3 / 5, bh = 22 * u, y = p->h * 32 / 100, i;
    char *s = words(p);

    snprintf(s, WORDS_SIZE, "YOU FINISHED P%d OF %d", p->menu->place,
             p->menu->cars);
    heading(p, vrx_menu_course_label(p->menu->circuit, p->menu->reversed), s,
            KEYS_BOTH);
    for (i = 0; i < OVER_ITEMS; i++) {
        if (row_shown(p->menu, i)) {
            button(p, i, (p->w - bw) / 2, y, bw, bh, 2 * u, label[i]);
            y += bh + 8 * u;
        }
    }
}

/* The circuit picked, and the three weathers (D-RAIN-6). */
static void layout_weather(page *p)
{
    static const char *const note[VRX_WEATHER_COUNT] = {
        "FULL GRIP", "SLIPPERY, LONGER BRAKING", "VERY SLIPPERY"
    };
    int u = p->u, y = p->h * 28 / 100, side = p->w * 31 / 100, i;
    int x = p->w * 6 / 100, bx = p->w * 43 / 100, bw = p->w * 51 / 100;

    heading(p, vrx_menu_mode_label(p->menu), "SELECT WEATHER", KEYS_BOTH);

    vrx_menu_add(p->b, VRX_MENU_FILL, VRX_COLOR_MENU_PANEL, x, y, side, side);
    track_view(p, p->menu->circuit, VRX_COLOR_MENU_TRACK, x + side / 8,
               y + side / 8, side * 3 / 4, side * 3 / 4);
    vrx_menu_frame(p->b, VRX_COLOR_MENU_BLACK, x, y, side, side, 2 * u);
    reversed_note(p, p->menu->reversed, x, y, side);
    vrx_menu_text(p->b, x + side / 2, y + side + 5 * u, u,
                  VRX_COLOR_MENU_TEXT,
                  vrx_menu_circuit_label(p->menu->circuit));
    for (i = 0; i < VRX_WEATHER_COUNT; i++) {
        int by = y + i * 40 * u;

        button(p, i, bx, by, bw, 22 * u, 2 * u, vrx_weather_name(i));
        vrx_menu_text(p->b, bx + bw / 2, by + 26 * u, u, VRX_COLOR_MENU_DIM,
                      note[i]);
    }
}

static void layout_result(page *p)
{
    const vrx_career *c = p->menu->career;
    int u = p->u, place = 1, y = p->h * 27 / 100;
    char *s = words(p);

    while (place < VRX_CAREER_CARS && c->last_order[place - 1] != 0) {
        place++;
    }
    snprintf(s, WORDS_SIZE, "YOU FINISHED P%d", place);
    heading(p, vrx_menu_course_label(
                   vrx_career_circuit(c->category, c->races - 1),
                   vrx_career_reversed(c->races - 1)),
            s, p->menu->has_replay ? "A / ENTER: SELECT" : KEYS_GO);
    layout_table(p, c->year_points, 1, y);
    s = words(p);
    snprintf(s, WORDS_SIZE, "%d POINTS TO SPEND", (int)c->points);
    vrx_menu_text(p->b, p->w / 2, y + 102 * u, u, VRX_COLOR_MENU_YELLOW, s);
    if (c->damage_on) {
        s = words(p);
        snprintf(s, WORDS_SIZE, "CAR DAMAGE %d%%", percent(c->damage));
        vrx_menu_text(p->b, p->w / 2, y + 113 * u, u, VRX_COLOR_MENU_TEXT, s);
    }
    if (p->menu->has_replay) {
        int bw = p->w * 36 / 100, gap = p->w * 4 / 100;
        int x = (p->w - 2 * bw - gap) / 2;

        button(p, 0, x, y + 124 * u, bw, 17 * u, u, "CONTINUE");
        button(p, 1, x + bw + gap, y + 124 * u, bw, 17 * u, u,
               "WATCH REPLAY");
    }
}

static void layout_standings(page *p)
{
    const vrx_career *c = p->menu->career;
    int screen = p->menu->screen, y = p->h * 27 / 100, year, won = 0;
    char *title = words(p), *s = words(p);
    uint8_t order[VRX_CAREER_CARS];

    if (screen == VRX_MENU_CAREER_END) {
        for (year = 0; year < VRX_CAREER_YEARS; year++) {
            won += c->titles >> year & 1;
        }
        heading(p, category_name(c->category), "CAREER COMPLETE", KEYS_BOTH);
        layout_table(p, c->total_points, 0, y);
        snprintf(s, WORDS_SIZE, "YOU WON %d OF %d YEARS", won,
                 VRX_CAREER_YEARS);
    } else {
        int over = screen == VRX_MENU_CAREER_YEAR;

        snprintf(title, WORDS_SIZE, over ? "YEAR %d COMPLETE"
                                         : "YEAR %d STANDINGS",
                 table_year(c));
        heading(p, category_name(c->category), title,
                over ? KEYS_GO : KEYS_BOTH);
        layout_table(p, c->year_points, 0, y);
        if (!over) {
            return;
        }
        vrx_career_table(c->year_points, order);
        snprintf(s, WORDS_SIZE, "CHAMPION: %s", vrx_career_driver(order[0]));
    }
    vrx_menu_text(p->b, p->w / 2, y + 106 * p->u, 2 * p->u,
                  VRX_COLOR_MENU_YELLOW, s);
}

void vrx_menu_career_layout(vrx_menu *menu, vrx_menu_builder *b, int w,
                            int h, int u)
{
    static const char *const damage[2] = { "NO DAMAGE", "CAR DAMAGE" };
    static const char *const damage_note[2] = {
        "HITS COST TIME ONLY",
        "HITS SLOW THE CAR, REPAIRS COST POINTS"
    };
    const char *open[2], *open_note[2];
    page p = { menu, b, w, h, u, 0 };

    switch (menu->screen) {
    case VRX_MENU_CAREER_OPEN: {
        const vrx_career *c = menu->career;
        char *s = words(&p);

        open[0] = vrx_career_finished(c) ? "FINAL RESULTS" : "CONTINUE";
        open[1] = "NEW CAREER";
        if (vrx_career_finished(c)) {
            snprintf(s, WORDS_SIZE, "%s", category_name(c->category));
        } else {
            snprintf(s, WORDS_SIZE, "%s, YEAR %d, RACE %d",
                     category_name(c->category),
                     c->races / VRX_CAREER_RACES_A_YEAR + 1,
                     c->races % VRX_CAREER_RACES_A_YEAR + 1);
        }
        open_note[0] = s;
        open_note[1] = "REPLACES THE SAVED CAREER";
        heading(&p, "", "CAREER", KEYS_BOTH);
        layout_list(&p, 2, open, open_note);
        break;
    }
    case VRX_MENU_CAREER_CATEGORY:
        heading(&p, "NEW CAREER", "SELECT CIRCUITS", KEYS_BOTH);
        layout_category(&p);
        break;
    case VRX_MENU_CAREER_CAR:
        heading(&p, "NEW CAREER", "SELECT CAR", KEYS_BOTH);
        layout_cars(&p);
        break;
    case VRX_MENU_CAREER_DAMAGE:
        heading(&p, "NEW CAREER", "CAR DAMAGE", KEYS_BOTH);
        layout_list(&p, 2, damage, damage_note);
        break;
    case VRX_MENU_CAREER_HUB:
        layout_hub(&p);
        break;
    case VRX_MENU_CAREER_RESULT:
        layout_result(&p);
        break;
    case VRX_MENU_RACE_OVER:
        layout_race_over(&p);
        break;
    case VRX_MENU_WEATHER:
        layout_weather(&p);
        break;
    case VRX_MENU_OPTIONS_LIST: {
        const char *item[OPTION_ITEMS] = { "HIGH-RES", "TRANSMISSION",
                                           "CONTROLS", "BACK" };
        const char *item_note[OPTION_ITEMS] = {
            "SATURN ONLY", "PC ONLY", "WHAT EACH BUTTON DOES IN A RACE", ""
        };

        if (menu->saturn) {
            item[0] = menu->options->high_res ? "HIGH-RES: ON"
                                              : "HIGH-RES: OFF";
            item_note[0] = "RACES IN 704X480, MAY RUN SLOWER";
        }
        if (menu->manual_works) {
            item[1] = menu->options->manual ? "MANUAL GEARS"
                                            : "AUTOMATIC GEARS";
            item_note[1] = menu->saturn /* the Saturn's pad */
                               ? "MANUAL: D-PAD UP AND DOWN"
                               : "MANUAL: E UP, F DOWN. PLAYER 2: O, L";
        }
        heading(&p, "", "OPTIONS", KEYS_BOTH);
        layout_list(&p, OPTION_ITEMS, item, item_note);
        break;
    }
    case VRX_MENU_CONTROLS:
        layout_controls(&p);
        break;
    default:
        layout_standings(&p);
        break;
    }
}
