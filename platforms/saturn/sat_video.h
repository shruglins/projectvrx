#ifndef VRX_SAT_VIDEO_H
#define VRX_SAT_VIDEO_H

/* VDP1 output of a quad list (S4-5, D-S4-16). VDP1 draws into the hidden one
 * of its two framebuffers; the pictures swap at a vertical blank once it is
 * done. */

#include <stdint.h>

#include "graphics/vrx_quads.h"

#define SAT_VIDEO_MAX_QUADS 1400 /* 700 before the whole-circuit view, D-CAMSW-4 */

/* Call from user_init, before the display is switched on. */
void sat_video_init(void);

/* Take the colours again, in the weather set now (D-RAIN-4). */
void sat_video_colors(void);

/* The quad list to fill for the next picture, empty. */
vrx_quad_list *sat_video_begin(void);

/* Sky above this screen row, ground from it down (0..VRX_QUADS_HEIGHT), shown
 * together with the next picture. */
void sat_video_horizon(int row);

/* Draw the list. Waits for the previous picture to be shown first. */
void sat_video_draw(void);

/* Show the picture at the next vertical blank (or the first one after VDP1
 * is done). */
void sat_video_show(void);

/* How long VDP1 took for the last finished list, timer counts. */
uint32_t sat_video_plot_time(void);

#endif /* VRX_SAT_VIDEO_H */
