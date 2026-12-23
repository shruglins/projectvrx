#ifndef VRX_WORLD_VRX_WEATHER_H
#define VRX_WORLD_VRX_WEATHER_H

/* The weather of a race (owner task 2026-12-22, D-RAIN-1..): dry, rain or
 * heavy rain, one for the whole race. It sets the grip of every surface and
 * the colours of the ground (vrx_palette.h). Dry is what the game always
 * was, bit for bit. No heap, no I/O. */

#include "math/fx32.h"

typedef enum vrx_weather {
    VRX_WEATHER_DRY = 0, /* at start */
    VRX_WEATHER_RAIN,
    VRX_WEATHER_HEAVY,
    VRX_WEATHER_COUNT
} vrx_weather;

/* Set it before vrx_circuit_load: the road takes its grip when it is
 * generated. Anything unknown is dry. */
void vrx_weather_set(int weather);
int vrx_weather_get(void);

/* "DRY", "RAIN", "HEAVY RAIN". */
const char *vrx_weather_name(int weather);

/* Grip multiplier of a vrx_surface in the weather set; dry it is
 * vrx_surface_friction. */
fx32 vrx_weather_grip(unsigned surface);

#endif /* VRX_WORLD_VRX_WEATHER_H */
