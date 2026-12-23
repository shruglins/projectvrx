#ifndef VRX_SAT_VIDEO_H
#define VRX_SAT_VIDEO_H

/* VDP1 output of a quad list (S4-5, D-S4-16). VDP1 draws into the hidden one
 * of its two framebuffers; the pictures swap at a vertical blank once it is
 * done. */

#include <stdbool.h>
#include <stdint.h>

#include "graphics/vrx_object_quads.h"
#include "graphics/vrx_quads.h"

#define SAT_VIDEO_MAX_QUADS 1400 /* 700 before the whole-circuit view, D-CAMSW-4 */

/* Call from user_init, before the display is switched on. */
void sat_video_init(void);

/* Races in 704x480 interlaced (D-OPT-2), or back to 352x240. Sets
 * vrx_quads_double too. For between pictures, with no job on the second CPU;
 * the screen shows only sky until the next picture. In high-res the VDP2
 * registers go out with their picture: do not call vdp2_sync. */
void sat_video_high_res(bool on);

/* From the vertical blank interrupts, every time: in high-res they show and
 * start the drawing of each field. */
void sat_video_blank_in(void);
void sat_video_blank_out(void);

/* High-res, for the runner: fields that showed the lines of the one before
 * because VDP1 was not done, and colours in use. */
uint32_t sat_video_fields_missed(void);
int sat_video_colors_used(void);

/* Take the colours again, in the weather set now (D-RAIN-4). */
void sat_video_colors(void);

/* The quad list to fill for the next picture, empty. */
vrx_quad_list *sat_video_begin(void);

/* Sky above this screen row, ground from it down (as vrx_view_horizon gives
 * it), shown together with the next picture. */
void sat_video_horizon(int row);

/* Draw the list, with the cars in their gaps if they were drawn apart (else
 * NULL). Waits for the previous picture to be shown first. Returns how many
 * quads did not fit (SAT_VIDEO_MAX_QUADS in all). */
uint32_t sat_video_draw(const vrx_cars_apart *cars);

/* The split screen (D-SFT-4), 352x240 only: the quads before number `second`
 * of the list and the cars of a in the upper half, the rest and b in the
 * lower one. Each half shows SAT_VIDEO_HALF rows of its picture, from row
 * SAT_VIDEO_CROP on. */
#define SAT_VIDEO_HALF (VRX_QUADS_HEIGHT / 2)
#define SAT_VIDEO_CROP 77
uint32_t sat_video_draw_halves(int second, const vrx_cars_apart *a,
                               const vrx_cars_apart *b);

/* Show the picture at the next vertical blank (or the first one after VDP1
 * is done). */
void sat_video_show(void);

/* How long VDP1 took for the last finished list, timer counts. */
uint32_t sat_video_plot_time(void);

#endif /* VRX_SAT_VIDEO_H */
