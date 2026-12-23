#ifndef VRX_GRAPHICS_VRX_HUD_H
#define VRX_GRAPHICS_VRX_HUD_H

/* The race HUD over a finished frame of the PC: the bands of vrx_hud_panel
 * at twice their size (D-HUD-3). */

#include <stdint.h>

#include "core/vrx_sim.h"
#include "graphics/vrx_hud_values.h"
#include "world/vrx_lap.h"

/* Speed, revs and gear at the bottom right (rows from VRX_HUD_TOP on) and
 * the lap times at the top right (rows below VRX_HUD_RACE_BOTTOM). */
#define VRX_HUD_TOP 346
void vrx_hud_draw(uint8_t *framebuffer_rgb, const vrx_sim_state *sim,
                  const vrx_lap_state *lap);

/* Race part (S5-5, D-S5-18): place, lap and the car damage at the top left,
 * rows below VRX_HUD_RACE_BOTTOM; the countdown or GO in the middle, FINISHED
 * with the place at the end. Nothing for a race without a grid
 * (VRX_RACE_FREE). */
struct vrx_race;
#define VRX_HUD_RACE_BOTTOM 134
void vrx_hud_draw_race(uint8_t *framebuffer_rgb, const struct vrx_race *race);

#endif /* VRX_GRAPHICS_VRX_HUD_H */
