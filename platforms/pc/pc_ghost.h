#ifndef VRX_PC_GHOST_H
#define VRX_PC_GHOST_H

/* Time trial on the PC (D-GHO-1..): the ghost of the best lap, its files in
 * %APPDATA%\ProjectVRX\ghosts and its part of the picture. Windows only.
 * Everything does nothing outside a time trial. */

#include <stdint.h>

#include "ai/vrx_race.h"
#include "graphics/vrx_scene.h"

/* A time trial starts from the grid: `race` just started with one car, on
 * the course (VRX_GHOST_COURSE) loaded in its weather. */
void pc_ghost_start(vrx_race *race, int course);

/* Another kind of race. */
void pc_ghost_off(void);

/* After every race tick. */
void pc_ghost_tick(const vrx_race *race);

/* Before vrx_render_frame, `blend` between the last two ticks; `player` is
 * the scene to be drawn. */
void pc_ghost_scene(const vrx_render_scene *player, float blend);

/* The difference to the ghost, over the finished picture. */
void pc_ghost_hud(uint8_t *framebuffer_rgb, const vrx_race *race);

#endif /* VRX_PC_GHOST_H */
