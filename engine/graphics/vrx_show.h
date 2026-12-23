#ifndef VRX_GRAPHICS_VRX_SHOW_H
#define VRX_GRAPHICS_VRX_SHOW_H

/* Presentation (D-SHOW-1..3): the parts of the intro, the title screen, the
 * demo and the podium that are not a window or a clock. Integers only, no
 * heap, no I/O, no buffers of its own. The PC uses it (platforms/pc/
 * pc_show.c); the Saturn does not build it yet. */

#include <stdint.h>

#include "ai/vrx_race.h"
#include "graphics/vrx_menu.h"

/* ---- Demo ---------------------------------------------------------------- */

#define VRX_SHOW_IDLE_FRAMES (25u * 60u) /* without a key: the demo starts */

/* Count one picture; 1 when the demo is due (the count starts again). */
int vrx_show_idle(uint32_t *frames, int any_key);

/* A race for looking at, on the loaded circuit: six cars, more laps than
 * anybody watches. `turn` changes the player's car. */
void vrx_show_race_start(vrx_race *race, int circuit, int turn);

/* Car 0's pedals and steering along the racing line, for vrx_race_step. */
void vrx_show_drive(const vrx_race *race, vrx_sim_input *out);

/* The car the cameras follow: the fastest opponent, which starts behind the
 * others and works its way through them. */
#define VRX_SHOW_CAR (VRX_RACE_MAX_CARS - 1)

/* ---- Podium -------------------------------------------------------------- */

#define VRX_SHOW_STEPS 3

typedef struct vrx_show_podium {
    uint8_t car[VRX_SHOW_STEPS];   /* car numbers of the race, winner first */
    uint8_t model[VRX_SHOW_STEPS]; /* what they drive */
    uint8_t place;                 /* the player's */
    uint32_t frames;               /* pictures shown so far */
    char text[24];
} vrx_show_podium;

/* Pictures until each step is up, the third place first, and until the
 * podium goes away by itself. */
#define VRX_SHOW_STEP_FRAMES   40u
#define VRX_SHOW_PODIUM_FRAMES (12u * 60u)

/* After a race the player finished. A race of fewer than three cars leaves
 * steps empty (car VRX_SHOW_NOBODY). */
#define VRX_SHOW_NOBODY 255
void vrx_show_podium_init(vrx_show_podium *p, const vrx_race *race);

/* Items for a width x height screen, back to front, as vrx_menu_layout.
 * They point into *p. */
int vrx_show_podium_layout(vrx_show_podium *p, int width, int height,
                           vrx_menu_draw *out);

#endif /* VRX_GRAPHICS_VRX_SHOW_H */
