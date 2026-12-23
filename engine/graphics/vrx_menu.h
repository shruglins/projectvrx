#ifndef VRX_GRAPHICS_VRX_MENU_H
#define VRX_GRAPHICS_VRX_MENU_H

/* Pre-race menus (owner task 2026-12-20, D-MENU-1..3): main screen, car
 * selection, circuit selection, weather, then the race.
 *
 * Shared by every backend: the state machine and the layout live here, as a
 * list of draw items for any screen size. The PC (640x480) and the Saturn
 * (352x240) only turn the items into pixels, so both menus look the same.
 * Portable: no heap, no I/O, integer only. */

#include <stdint.h>

#include "career/vrx_career.h"
#include "career/vrx_records.h"
#include "core/vrx_options.h"
#include "math/fx32.h"

typedef enum vrx_menu_screen {
    VRX_MENU_MAIN = 0,
    VRX_MENU_CAR,
    VRX_MENU_CIRCUIT,
    VRX_MENU_TIME,  /* day or night, on asphalt circuits (D-NGT-5) */
    VRX_MENU_START, /* a race was picked: start it (vrx_menu.career_race
                     * says which kind) */
    /* Career mode (D-CRR-4), vrx_menu_career.c. */
    VRX_MENU_CAREER_OPEN,     /* continue the saved career, or a new one */
    VRX_MENU_CAREER_CATEGORY, /* asphalt or off-road */
    VRX_MENU_CAREER_CAR,      /* asphalt only: one of the saloons */
    VRX_MENU_CAREER_DAMAGE,   /* car damage off or on */
    VRX_MENU_CAREER_HUB,      /* next race, upgrades, repair, standings */
    VRX_MENU_CAREER_STANDINGS,
    VRX_MENU_CAREER_RESULT,   /* after a race */
    VRX_MENU_CAREER_YEAR,     /* after the last race of a year */
    VRX_MENU_CAREER_END,      /* after the last race of the career */
    VRX_MENU_RACE_OVER,       /* after an arcade race (D-CRR-10) */
    VRX_MENU_WEATHER,         /* arcade, after the circuit (D-RAIN-6) */
    VRX_MENU_OPTIONS_LIST,    /* the settings (D-OPT-1) */
    VRX_MENU_CONTROLS,        /* what each key or button does (D-OPT-4) */
    VRX_MENU_RECORDS_LIST,    /* best times, cursor = course (D-REC-3) */
    VRX_MENU_NAME,            /* name of a new record, cursor = letter */
    /* Two players (D-TWO-2), vrx_menu_two.c. */
    VRX_MENU_CAR_2,     /* the second player's car */
    VRX_MENU_TWO_RESULT /* after their race */
} vrx_menu_screen;

enum {
    VRX_MENU_ARCADE = 0,
    VRX_MENU_TIME_TRIAL, /* only with vrx_menu_set_time_trial */
    VRX_MENU_TWO_PLAYERS, /* only with vrx_menu_set_two_players */
    VRX_MENU_CAREER,  /* only with vrx_menu_set_career */
    VRX_MENU_RECORDS, /* only with vrx_menu_set_records */
    VRX_MENU_OPTIONS, /* only with vrx_menu_set_options */
    VRX_MENU_MAIN_ITEMS,
    VRX_MENU_SLOTS = 6,    /* squares on the circuit screen ... */
    VRX_MENU_COLUMNS = 3,  /* ... in rows of this many (D-ASP-3) */
    VRX_MENU_CAR_SLOTS = 4, /* squares on the car screen (buggy-5) */
    VRX_MENU_TIMES = 2      /* day, night */
};

/* Edges since the last update (pressed now, not before). */
typedef struct vrx_menu_input {
    uint8_t up, down, left, right;
    uint8_t confirm; /* PC Enter or Space; Saturn A, C or START */
    uint8_t back;    /* PC Backspace; Saturn B */
    uint8_t reverse; /* PC R: the other direction (D-REV-4) */
} vrx_menu_input;

typedef struct vrx_menu {
    int screen;   /* vrx_menu_screen */
    int cursor;   /* item or square under the selection */
    int car;      /* vrx_car_model_id picked (or the one shown first) */
    int circuit;  /* vrx_circuit_id picked */
    int night;    /* 1 = race in the dark; 0 in the career and off-road. The
                   * backend sets it to the last race's after vrx_menu_init */
    int weather;  /* vrx_weather picked, for arcade by day; a career race has
                   * its own (vrx_career_weather), a night race is dry */
    uint8_t can_reverse; /* vrx_menu_set_reversed was called */
    uint8_t reversed; /* arcade: the circuit the other way round. A career
                       * race has its own (vrx_career_reversed) */
    uint32_t frames; /* updates since the start: turns the selected car */
    uint32_t changes; /* counts every change of screen or cursor, so a
                       * backend can redraw what is static only then */
    int accepted; /* the last update's confirm did something (sounds) */
    /* Career mode (D-CRR-4). */
    vrx_career *career;   /* the backend's; NULL = CAREER greyed out */
    int career_race;      /* on VRX_MENU_START: 1 = the career's next race,
                           * car and circuit are set to it */
    uint32_t career_changes; /* counts changes of *career: save it then */
    /* Time trial (D-GHO-1): the arcade's screens, another race. */
    int time_trial_works; /* this machine has it */
    int time_trial;       /* on VRX_MENU_START: 1 = alone against the ghost */
    /* Options (D-OPT-1). */
    vrx_options *options; /* the backend's; NULL = OPTIONS greyed out */
    int saturn;           /* 1 = Saturn: high-res works, pad in CONTROLS */
    int manual_works;     /* the gears can be shifted by hand (D-TRN-1) */
    uint32_t option_changes; /* counts changes of *options: save it then */
    /* Records (D-REC-3). */
    vrx_records *records; /* the backend's; NULL = RECORDS greyed out */
    uint32_t record_changes; /* counts new names in *records: save it then */
    vrx_records_new made;    /* what VRX_MENU_NAME is about */
    uint8_t records_mode;    /* vrx_record_mode shown */
    uint8_t screen_after, cursor_after; /* where VRX_MENU_NAME goes on to */
    char name[VRX_RECORD_NAME + 1];     /* being entered */
    uint8_t new_category, new_car; /* of the career being created */
    uint32_t clock, chance; /* updates so far, and a number made of when the
                             * buttons were pressed: a new career's weather */
    /* After a race (D-CRR-10, D-CRR-13). */
    uint8_t place, cars;  /* the player's place, of so many */
    uint8_t has_replay;   /* WATCH REPLAY is offered */
    int replay;           /* on VRX_MENU_START: 1 = show the replay of the
                           * last race instead of starting one */
    /* Two players (D-TWO-2). */
    uint8_t two_works;    /* this machine has the mode */
    uint8_t two_players;  /* on VRX_MENU_START: 1 = their race, `car` and
                           * `car2` against each other */
    uint8_t place2;       /* the second player's place; `place` is the
                           * first's */
    int car2;
    char text[16][40];    /* the words of the last layout */
} vrx_menu;

/* Main screen, ARCADE selected; car and circuit the first ones shown when
 * their screens open. */
void vrx_menu_init(vrx_menu *menu, int car, int circuit);

/* Make CAREER available, after vrx_menu_init. The menu reads and changes
 * *career, which stays the backend's. */
void vrx_menu_set_career(vrx_menu *menu, vrx_career *career);

/* Make OPTIONS available, after vrx_menu_init. The menu changes *options,
 * which stays the backend's. saturn: 0 on the PC, where the high-res setting
 * is shown but cannot be changed, and CONTROLS lists the keyboard. */
void vrx_menu_set_options(vrx_menu *menu, vrx_options *options,
                          int saturn);

/* Make RECORDS available, after vrx_menu_init. The menu shows *records and
 * puts names in it; it stays the backend's. */
void vrx_menu_set_records(vrx_menu *menu, vrx_records *records);

/* Ask for the name of new records first, then go on to the screen that is
 * open now. Nothing when *made has no place. The records are in the table
 * already, under the last name used. */
void vrx_menu_enter_name(vrx_menu *menu, const vrx_records_new *made);

/* The backend has buttons to shift gears: TRANSMISSION in the options can be
 * changed. After vrx_menu_set_options; off until then. */
void vrx_menu_set_transmission(vrx_menu *menu, int works);

/* Make TIME TRIAL available, after vrx_menu_init. */
void vrx_menu_set_time_trial(vrx_menu *menu, int on);

/* Make 2 PLAYERS available, after vrx_menu_init, with the second player's
 * car shown first. */
void vrx_menu_set_two_players(vrx_menu *menu, int car2);

/* Open on the result of a race of two players: their places, of `cars`. */
void vrx_menu_two_result(vrx_menu *menu, int place1, int place2, int cars);

/* The weather shown first, after vrx_menu_init (which starts with dry). */
void vrx_menu_set_weather(vrx_menu *menu, int weather);

/* Let the circuit screen change the direction (D-REV-4), after
 * vrx_menu_init; `on` is the one shown first. Without this arcade races go
 * forwards. */
void vrx_menu_set_reversed(vrx_menu *menu, int on);

/* Open on the result of the career race just counted
 * (vrx_career_race_end), instead of on the main screen. */
void vrx_menu_career_result(vrx_menu *menu);

/* Open on the screen after an arcade race: race again with the same car,
 * circuit and weather, or the main menu. */
void vrx_menu_race_over(vrx_menu *menu, int place, int cars);

/* Offer WATCH REPLAY on these two screens. */
void vrx_menu_set_replay(vrx_menu *menu, int on);

/* One frame. Returns 1 once a race is picked (screen VRX_MENU_START). */
int vrx_menu_update(vrx_menu *menu, const vrx_menu_input *input);

/* Can item `index` of the main, car, circuit or time screen be selected? CAREER
 * also needs a career (vrx_menu_set_career), RECORDS its table
 * (vrx_menu_set_records) and OPTIONS its settings (vrx_menu_set_options),
 * which this does not know. */
int vrx_menu_enabled(int screen, int index);

/* What a square shows: a car model, a circuit, or -1 for an empty one. */
int vrx_menu_slot_car(int slot);
int vrx_menu_slot_circuit(int slot);

/* ---- Layout ------------------------------------------------------------ */

typedef enum vrx_menu_draw_kind {
    VRX_MENU_FILL = 0, /* rectangle */
    VRX_MENU_FRAME,    /* rectangle outline, `thick` pixels inside x,y,w,h */
    VRX_MENU_TEXT,     /* text at x,y (top left), 5x7 font times `scale` */
    VRX_MENU_CAR_VIEW, /* car `id` turned by `yaw`, centred in x,y,w,h */
    VRX_MENU_TRACK     /* track line of circuit `id`, fitted to x,y,w,h */
} vrx_menu_draw_kind;

typedef struct vrx_menu_draw {
    uint8_t kind;  /* vrx_menu_draw_kind */
    uint8_t color; /* vrx_color */
    uint8_t scale; /* text */
    uint8_t thick; /* frame and track line width, pixels */
    int16_t x, y, w, h;
    int16_t id;    /* car model or circuit */
    fx_turn yaw;   /* car */
    const char *text;
} vrx_menu_draw;

#define VRX_MENU_MAX_DRAW 96

/* The items of the current screen for a width x height screen, back to
 * front. Returns the count (at most VRX_MENU_MAX_DRAW). Writes menu->text,
 * which the items point into. */
int vrx_menu_layout(vrx_menu *menu, int width, int height,
                    vrx_menu_draw *out);

/* Points of the track line of `circuit` fitted inside x,y,w,h (aspect kept,
 * centred), as x,y pairs; the last point repeats the first. Returns the
 * count, 0 for an unknown circuit. */
#define VRX_MENU_TRACK_STEPS 4 /* points per control point ... */
#define VRX_MENU_TRACK_LONG 24 /* ... but one on circuits with more than this
                                * many: enough at this size, and the Saturn
                                * draws a quad per point (D-ASP-3) */
#define VRX_MENU_MAX_TRACK_POINTS (64 * VRX_MENU_TRACK_STEPS + 1)
int vrx_menu_track_line(int circuit, int x, int y, int w, int h,
                        int16_t (*out)[2], int max);

/* ---- Car views ----------------------------------------------------------
 * Every backend draws a car view the same way: the model alone at the
 * origin, turned by the item's yaw, seen from a fixed camera ahead, right
 * and above it (vrx_menu_car_scene fills a vrx_render_scene). The camera
 * distance makes the car about `box` pixels wide on a screen whose focal
 * length is `focal` pixels; the car's centre lands on the screen centre, so
 * the backend moves the picture to the square's centre. */
struct vrx_render_scene;
void vrx_menu_car_scene(struct vrx_render_scene *scene, int car, fx_turn yaw,
                        int focal, int box);

#endif /* VRX_GRAPHICS_VRX_MENU_H */
