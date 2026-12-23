#ifndef SAT_HUD_H
#define SAT_HUD_H

/* Race HUD on the VDP2 (S4-7): a 16-colour bitmap on NBG0, in front of the
 * VDP1 picture. The bands of vrx_hud_panel.h, the same as the PC's (D-HUD-3),
 * and the countdown (D-HUD-1) and the pause menu in the middle. */

#include <stdbool.h>

#include "graphics/vrx_hud_values.h"
#include "graphics/vrx_pause.h"

/* Draw what never changes; call once, after the display mode is set. Without
 * `panel` the layer is empty, for sat_hud_half. */
void sat_hud_init(bool panel);

/* Show or hide the layer, from the next vdp2_sync on. */
void sat_hud_show(bool on);

/* High-res races, where the text layer is too small to read: the top line in
 * this layer, "" = none. alone: nothing else of the HUD (the replay). */
void sat_hud_line(const char *text, bool alone);

/* Write what changed since the last call. The top band shows when `panel` is
 * set: the times, and with a grid the place, the lap and in career mode the
 * car damage. The countdown, GO and FINISHED show in the middle whenever the
 * race has them. */
void sat_hud_update(const vrx_hud_values *hud, const vrx_hud_race *race,
                    bool panel);

/* A few letters (10) of a time trial under the top band (D-SFT-3), "" = none:
 * the difference to the ghost. color: VRX_HUD_* of vrx_hud_panel.h. */
void sat_hud_trial(const char *text, int color);

/* The split screen (D-SFT-4): everything of player `half` (0, 1) as plain
 * text in their half. Not while the pause menu is open. */
void sat_hud_half(int half, const vrx_hud_values *hud,
                  const vrx_hud_race *race);

/* The pause menu in the middle (D-PAU-1), in place of the countdown, while
 * it is open; writes only what changed. */
void sat_hud_pause(const vrx_pause *pause);

#endif /* SAT_HUD_H */
