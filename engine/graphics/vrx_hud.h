#ifndef VRX_GRAPHICS_VRX_HUD_H
#define VRX_GRAPHICS_VRX_HUD_H

/* Driver HUD (S3c, D-S3-41): speed, gear, rpm and lap times, drawn over a
 * finished frame with vrx_overlay. Uses only rows y >= VRX_HUD_TOP. */

#include <stdint.h>

#include "core/vrx_sim.h"
#include "world/vrx_lap.h"

#define VRX_HUD_TOP 408

/* "M:SS.hh" from sim ticks (hundredths truncated); 0 ticks -> "-:--.--".
 * Returns the snprintf-style length. */
int vrx_hud_format_time(uint32_t ticks, char *buf, int cap);

void vrx_hud_draw(uint8_t *framebuffer_rgb, const vrx_sim_state *sim,
                  const vrx_lap_state *lap);

#endif /* VRX_GRAPHICS_VRX_HUD_H */
