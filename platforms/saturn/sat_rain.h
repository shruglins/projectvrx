#ifndef VRX_SAT_RAIN_H
#define VRX_SAT_RAIN_H

/* Rain in front of the race (D-RAIN-5): tiles on the VDP2's NBG2, added to
 * the picture (black adds nothing), over VDP1 and under the HUD, and the
 * grey light as the VDP2's colour offset. Costs no VDP1 time and a few
 * register writes per picture. Portable part: engine/graphics/vrx_rain.h. */

#include <stdint.h>

#include "graphics/vrx_quads.h"

/* The race starts in the weather set (vrx_weather.h): rain, or nothing.
 * After sat_hud_init, which sets the reads of the same video RAM bank. */
void sat_rain_start(void);

/* The rain of the next picture, `ticks` after the one before. */
void sat_rain_view(const vrx_view *view, const fx32 velocity[3],
                   uint32_t ticks);

/* No rain and the normal light: menus and pages of text. */
void sat_rain_hide(void);

/* In the vertical blank interrupt: the colours of the picture that is shown
 * now. */
void sat_rain_blank(void);

#endif /* VRX_SAT_RAIN_H */
