#ifndef VRX_GRAPHICS_VRX_RENDER_H
#define VRX_GRAPHICS_VRX_RENDER_H

/* Software renderer of the PC backend (S3a, D-S3-1..7). It implements the
 * scene of vrx_scene.h with small3dlib into an RGB888 framebuffer. SDL-free
 * and headless-testable; platforms/pc/pc_render.c shows the framebuffer in an
 * SDL2 window.
 *
 * Backends share the scene, the palette and the world data, not this file
 * (D-S4-5): the Saturn has no framebuffer to hand over and draws the quads
 * of vrx_quads.h.
 *
 * The renderer READS sim state and NEVER writes it; the frozen S2c/S2d
 * physics is not modified. fx32 -> drawing-unit conversion happens inside
 * the render core (the renderer may convert sim state for drawing).
 */

#include <stdint.h>

#include "graphics/vrx_scene.h"
#include "graphics/vrx_shadow.h"
#include "math/fx32.h"

/* Internal resolution is fixed (D-S3-4): the PC backend scales/blits this
 * buffer to the window. PC only. */
#define VRX_RENDER_WIDTH           640
#define VRX_RENDER_HEIGHT          480
#define VRX_RENDER_BYTES_PER_PIXEL 3

/* Per-stage CPU timing (D-S3-6, spec section 16). The core never does
 * I/O; it records stage durations in us here and the host prints them.
 * Note: small3dlib fuses transform/project/visibility/rasterize inside
 * S3L_drawScene, so the explicit stages are: collect (scene -> models +
 * camera), cull (model-level visibility), rasterize (the whole
 * drawScene call) and present (framebuffer handoff). Splitting the
 * library-internal stages would mean forking small3dlib - out of S3a
 * scope (see CURRENT_STATE "Key facts learned"). */
typedef struct vrx_render_timings {
    uint32_t collect_us;   /* scene input -> render models + camera */
    uint32_t cull_us;      /* model-level visibility cull */
    uint32_t rasterize_us; /* S3L_newFrame + S3L_drawScene */
    uint32_t present_us;   /* framebuffer handoff (core: no extra work) */
} vrx_render_timings;

/* Clock hook: returns microseconds (D-S3-45). Injected by the host so the library
 * stays pure (no wall-clock calls inside the engine). NULL disables
 * timing (the timings struct is then zeroed). */
typedef int64_t (*vrx_render_clock_fn)(void);

/* Init/shutdown. resize is part of the interface (D-S3-3) but the S3a
 * core keeps the fixed 640x480 grid (D-S3-4): it is a no-op for now. */
void vrx_render_init(vrx_render_clock_fn now_us);

/* Blend two snapshots of consecutive sim ticks for a frame drawn between
 * them (D-S3-50): t = 0 gives a, t = 1 gives b. Positions, angles (shortest
 * way round), suspension and the camera are blended; switches, the tick and
 * the wheel speeds come from b. */
void vrx_render_scene_lerp(const vrx_render_scene *a,
                           const vrx_render_scene *b, float t,
                           vrx_render_scene *out);
void vrx_render_resize(uint32_t width, uint32_t height);

/* Opponent cars drawn with every following frame (S5-1): `count` scenes,
 * of which only the car fields and sim_tick are read. The array belongs to
 * the caller and must stay valid; NULL or 0 draws none (the default after
 * vrx_render_init). Each car is drawn in its own colour,
 * VRX_COLOR_OPPONENT + index. */
#define VRX_RENDER_MAX_OPPONENTS VRX_SCENE_MAX_OPPONENTS
void vrx_render_set_opponents(const vrx_render_scene *cars, int count);

/* A ghost car (D-GHO-3) drawn over every following frame, translucent and
 * pale blue, hidden by what stands before it: 0 = nothing of it to 1 = solid.
 * Of the scene only the car fields and sim_tick are read; it belongs to the
 * caller and must stay valid. NULL draws none (the default). It takes the
 * place of the last opponent: not with VRX_RENDER_MAX_OPPONENTS of them. */
void vrx_render_set_ghost(const vrx_render_scene *car, float strength);

void vrx_render_shutdown(void);

/* Shadows drawn with every following frame (D-SHD-1): one per car that is on
 * the ground or above it, and one under every tree when the scenery is on.
 * The array belongs to the caller and must stay valid; NULL draws none, not
 * under the trees either (the default after vrx_render_init). */
#define VRX_RENDER_MAX_SHADOWS (1 + VRX_RENDER_MAX_OPPONENTS)
void vrx_render_set_shadows(const vrx_shadow *shadows, int count);

/* Render one frame into framebuffer_rgb: VRX_RENDER_WIDTH *
 * VRX_RENDER_HEIGHT * VRX_RENDER_BYTES_PER_PIXEL bytes, RGB888,
 * caller-owned. timings may be NULL. The framebuffer is cleared first,
 * so unrasterized pixels are black. */
void vrx_render_frame(const vrx_render_scene *scene,
                      uint8_t *framebuffer_rgb,
                      vrx_render_timings *timings);

/* Static memory of the render path in bytes (S3d, D-S3-46): array
 * capacities, not per-circuit usage; there is no heap. Excludes code,
 * constants, stack, sim state and host-only buffers. */
typedef struct vrx_render_memory {
    uint32_t framebuffer; /* RGB888 target (caller-owned) */
    uint32_t z_buffer;
    uint32_t meshes;      /* car, ground, track and scenery scratch */
    uint32_t world;       /* track singleton + scenery placement */
    uint32_t total;
} vrx_render_memory;

void vrx_render_memory_get(vrx_render_memory *out);

#endif /* VRX_GRAPHICS_VRX_RENDER_H */