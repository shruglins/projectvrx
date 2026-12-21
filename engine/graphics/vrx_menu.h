#ifndef VRX_GRAPHICS_VRX_MENU_H
#define VRX_GRAPHICS_VRX_MENU_H

/* Pre-race menus (owner task 2026-12-20, D-MENU-1..3): main screen, car
 * selection, circuit selection, then the race.
 *
 * Shared by every backend: the state machine and the layout live here, as a
 * list of draw items for any screen size. The PC (640x480) and the Saturn
 * (352x240) only turn the items into pixels, so both menus look the same.
 * Portable: no heap, no I/O, integer only. */

#include <stdint.h>

#include "math/fx32.h"

typedef enum vrx_menu_screen {
    VRX_MENU_MAIN = 0,
    VRX_MENU_CAR,
    VRX_MENU_CIRCUIT,
    VRX_MENU_START /* a circuit was picked: start the race */
} vrx_menu_screen;

enum {
    VRX_MENU_ARCADE = 0,
    VRX_MENU_CAREER,  /* shown, not available yet */
    VRX_MENU_OPTIONS, /* shown, not available yet */
    VRX_MENU_MAIN_ITEMS,
    VRX_MENU_SLOTS = 5,    /* squares on the circuit screen ... */
    VRX_MENU_COLUMNS = 3,  /* ... in rows of this many (D-ASP-3) */
    VRX_MENU_CAR_SLOTS = 4 /* squares on the car screen (buggy-5) */
};

/* Edges since the last update (pressed now, not before). */
typedef struct vrx_menu_input {
    uint8_t up, down, left, right;
    uint8_t confirm; /* PC Enter or Space; Saturn A, C or START */
    uint8_t back;    /* PC Backspace; Saturn B */
} vrx_menu_input;

typedef struct vrx_menu {
    int screen;   /* vrx_menu_screen */
    int cursor;   /* item or square under the selection */
    int car;      /* vrx_car_model_id picked (or the one shown first) */
    int circuit;  /* vrx_circuit_id picked */
    uint32_t frames; /* updates since the start: turns the selected car */
    uint32_t changes; /* counts every change of screen or cursor, so a
                       * backend can redraw what is static only then */
} vrx_menu;

/* Main screen, ARCADE selected; car and circuit the first ones shown when
 * their screens open. */
void vrx_menu_init(vrx_menu *menu, int car, int circuit);

/* One frame. Returns 1 once a circuit is picked (screen VRX_MENU_START). */
int vrx_menu_update(vrx_menu *menu, const vrx_menu_input *input);

/* Can item `index` of `screen` be selected? */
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

#define VRX_MENU_MAX_DRAW 32

/* The items of the current screen for a width x height screen, back to
 * front. Returns the count (at most VRX_MENU_MAX_DRAW). */
int vrx_menu_layout(const vrx_menu *menu, int width, int height,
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
