#ifndef SAT_HUD_H
#define SAT_HUD_H

/* Driver HUD on the VDP2 (S4-7): a 16-colour bitmap on NBG0, in front of the
 * VDP1 picture. Same numbers as the PC HUD (vrx_hud_values), same font. The
 * race panel and the countdown (D-HUD-1) come from vrx_hud_race_get, like
 * the PC's. */

#include <stdbool.h>

#include "graphics/vrx_hud_values.h"
#include "graphics/vrx_pause.h"

/* Draw the panels; call once, after the display mode is set. */
void sat_hud_init(void);

/* Show or hide the layer, from the next vdp2_sync on. */
void sat_hud_show(bool on);

/* High-res races, where the text layer is too small to read: the top line in
 * this layer, "" = none. alone: nothing else of the HUD (the replay). */
void sat_hud_line(const char *text, bool alone);

/* Write what changed since the last call. The race panel (place and lap,
 * top left) shows when `panel` is set and the race has a grid; the
 * countdown, GO and FINISHED show in the middle whenever the race has
 * them. The car damage stands beside the race panel when the race has it
 * (career mode). */
void sat_hud_update(const vrx_hud_values *hud, const vrx_hud_race *race,
                    bool panel);

/* The pause menu in the middle (D-PAU-1), in place of the countdown, while
 * it is open; writes only what changed. */
void sat_hud_pause(const vrx_pause *pause);

#endif /* SAT_HUD_H */
