#ifndef VRX_PLATFORMS_PC_PC_RENDER_H
#define VRX_PLATFORMS_PC_PC_RENDER_H

/* SDL2 present glue for the PC build (S3a, D-S3-2/D-S3-7).
 *
 * _WIN32 only: the Linux cross-build of the vrx exe keeps the S2e-a
 * terminal driver and never calls these (D-S3-7). The portable render
 * core (engine/graphics/vrx_render.c) is SDL-free and runs everywhere;
 * this file only wraps the fixed internal framebuffer in a window.
 *
 * Input is NOT routed through SDL: main.c keeps the S2e-a
 * GetAsyncKeyState driver (exact held semantics, D-S3-2). */

#include <stdint.h>

#include "graphics/vrx_render.h"

/* Create the SDL window + renderer + streaming texture. Returns 0 on
 * success, -1 on failure (reason printed to stderr). */
int pc_render_init(void);

/* Poll SDL events; returns 1 when the window was closed (quit
 * requested). Call once per frame before rendering. */
int pc_render_poll_quit(void);

/* Blit one RGB888 framebuffer (VRX_RENDER_WIDTH x VRX_RENDER_HEIGHT,
 * caller-owned; see vrx_render.h) scaled to the window. */
void pc_render_present(const uint8_t *framebuffer_rgb);

void pc_render_shutdown(void);

#endif /* VRX_PLATFORMS_PC_PC_RENDER_H */