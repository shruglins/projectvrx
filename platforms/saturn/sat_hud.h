#ifndef SAT_HUD_H
#define SAT_HUD_H

/* Driver HUD on the VDP2 (S4-7): a 16-colour bitmap on NBG0, in front of the
 * VDP1 picture. Same numbers as the PC HUD (vrx_hud_values), same font. */

#include <stdbool.h>

#include "graphics/vrx_hud_values.h"

/* Draw the panels; call once, after the display mode is set. */
void sat_hud_init(void);

/* Show or hide the layer, from the next vdp2_sync on. */
void sat_hud_show(bool on);

/* Write what changed since the last call. */
void sat_hud_update(const vrx_hud_values *hud);

#endif /* SAT_HUD_H */
