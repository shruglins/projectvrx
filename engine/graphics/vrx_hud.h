#ifndef VRX_GRAPHICS_VRX_HUD_H
#define VRX_GRAPHICS_VRX_HUD_H

/* Driver HUD (S3c, D-S3-41): speed, gear, rpm and lap times, drawn over a
 * finished frame with vrx_overlay. The numbers come from vrx_hud_values.
 * Uses only rows y >= VRX_HUD_TOP. */

#include <stdint.h>

#include "core/vrx_sim.h"
#include "graphics/vrx_hud_values.h"
#include "world/vrx_lap.h"

#define VRX_HUD_TOP 408

void vrx_hud_draw(uint8_t *framebuffer_rgb, const vrx_sim_state *sim,
                  const vrx_lap_state *lap);

/* Race panel (S5-5, D-S5-18): place "P n/6" and "LAP l/L" top left, the
 * countdown or GO in the middle, FINISHED with the place at the end. Uses
 * only rows y < VRX_HUD_RACE_BOTTOM and the middle band; nothing for a
 * race without a grid (VRX_RACE_FREE). */
struct vrx_race;
#define VRX_HUD_RACE_BOTTOM 64
void vrx_hud_draw_race(uint8_t *framebuffer_rgb, const struct vrx_race *race);

#endif /* VRX_GRAPHICS_VRX_HUD_H */
