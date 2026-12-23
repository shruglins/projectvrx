#ifndef VRX_GRAPHICS_VRX_RAIN_H
#define VRX_GRAPHICS_VRX_RAIN_H

/* Falling rain (D-RAIN-5): one sheet of see-through streaks in front of the
 * race and behind the HUD. It scrolls down, and which streaks shine changes
 * all the time, so the eye does not follow single ones. The Saturn has the
 * sheet as VDP2 tiles and only moves it and changes 15 colours
 * (platforms/saturn/sat_rain.c); the PC draws the streaks. Integers only, no
 * heap, no I/O. */

#include <stdint.h>

#include "math/fx32.h"

/* The sheet repeats every so many pixels of a 240-line screen. */
#define VRX_RAIN_W 256
#define VRX_RAIN_H 128
#define VRX_RAIN_STREAKS 96
#define VRX_RAIN_GROUPS  15 /* streaks of a group shine together */

/* Streaks lean -VRX_RAIN_LEANS .. VRX_RAIN_LEANS quarters of a pixel to the
 * right for every pixel they fall. */
#define VRX_RAIN_LEANS 2

typedef struct vrx_rain_streak {
    uint8_t x, y;   /* top end */
    uint8_t length; /* pixels down */
    uint8_t group;  /* 1..VRX_RAIN_GROUPS */
} vrx_rain_streak;

/* Always the same ones. */
void vrx_rain_streaks(vrx_rain_streak out[VRX_RAIN_STREAKS]);

/* Pixels to the right of its top end a streak is, `down` pixels below. */
int vrx_rain_shift(int lean, int down);

typedef struct vrx_rain {
    int x, y;       /* the sheet has moved right and down so far, within its
                     * size */
    int lean;
    uint32_t step;  /* counts updates: the flicker */
    fx_turn heading;
    uint8_t valid;  /* heading is the last update's */
    fx32 turning;   /* turn units a tick, smoothed */
} vrx_rain;

void vrx_rain_reset(vrx_rain *r);

/* How fast a car with this velocity goes past the rain, about. */
fx32 vrx_rain_speed(const fx32 velocity[3]);

/* One picture later: `ticks` of 1/60 s, the camera's heading now, the car's
 * speed. The rain falls faster past a fast car, and leans against the turn
 * like everything else in the picture. */
void vrx_rain_update(vrx_rain *r, uint32_t ticks, fx_turn heading,
                     fx32 speed);

/* The light a group adds to the picture in this one: 0 (not seen) .. 255 per
 * channel. Nothing in the dry. */
void vrx_rain_color(const vrx_rain *r, int weather, int group,
                    uint8_t out[3]);

/* The grey light: what the weather adds to every colour of the picture,
 * negative; 0 in the dry. */
void vrx_rain_light(int weather, int16_t out[3]);

/* Grey light and streaks over a finished RGB888 picture, before the HUD. */
void vrx_rain_draw(uint8_t *fb, int width, int height, const vrx_rain *r,
                   int weather);

#endif /* VRX_GRAPHICS_VRX_RAIN_H */
