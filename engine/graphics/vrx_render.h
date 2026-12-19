#ifndef VRX_GRAPHICS_VRX_RENDER_H
#define VRX_GRAPHICS_VRX_RENDER_H

/* S3a renderer foundation (D-S3-1..7, D-S3-3).
 *
 * Spec principle 2: the PC, Saturn and 32X backends implement the same
 * interface. The portable core (engine/graphics/vrx_render.c) is SDL-free
 * and headless-testable (spec principle 1: vrx_core stays SDL-free); the
 * PC present glue (platforms/pc/pc_render.c) wraps the fixed internal
 * framebuffer in an SDL2 window.
 *
 * The renderer READS sim state and NEVER writes it; the frozen S2c/S2d
 * physics is not modified. fx32 -> drawing-unit conversion happens inside
 * the render core (the renderer may convert sim state for drawing).
 */

#include <stdint.h>

#include "math/fx32.h"

/* Internal resolution is fixed (D-S3-4): the PC backend scales/blits this
 * buffer to the window; the Saturn target uses the same grid. */
#define VRX_RENDER_WIDTH           640
#define VRX_RENDER_HEIGHT          480
#define VRX_RENDER_BYTES_PER_PIXEL 3

/* Scene input for one frame: everything the renderer needs. S3a scope
 * is car + ground; S3b-3 adds the track road mesh (D-S3-18): the render
 * core reads the v1 track singleton (read-only) when draw_track is set. */
typedef struct vrx_render_scene {
    fx32 car_position[3]; /* m, world frame: +X right, +Y up, +Z fwd.
                           * The CoM: the car mesh is built in body space
                           * around it (D-S3-26). */
    fx_turn car_yaw;      /* turn units; + = right (nose toward +X) */
    fx_turn car_pitch;    /* turn units; + = nose up */
    fx_turn car_roll;     /* turn units; + = right side down */

    /* Car physical elements (D-S3-28, owner task 2026-12-19): read-only
     * sim-state snapshot the wheel/strut mesh is built from. Wheel order
     * 0=FL, 1=FR, 2=RL, 3=RR (vrx_physics.h). Zero-filled scenes render
     * the wheels clamped to full bump (defensive, never crash). */
    fx32 car_steer;           /* turn units, + = right (front wheels);
                               * same type/units as the sim's steering */
    fx32 wheel_suspension[4]; /* m per wheel (suspension length) */
    fx32 wheel_speed[4];      /* m/s per wheel: drives the visual spin
                               * phase (render-core float accumulator) */
    uint32_t sim_tick;        /* sim tick of this snapshot (spin dt) */

    int draw_ground; /* 1 = draw the ground plane (tests may disable) */
    int draw_track;  /* 1 = draw the road mesh from the initialized v1
                      * track singleton (S3b-3, D-S3-18); 0 keeps S3a
                      * behaviour. No-op when no track is initialized. */

    int draw_scenery; /* 1 = draw the vrx_scenery singleton over a sky
                       * background (S3d, D-S3-47); 0 = neither. Without
                       * placed scenery only the sky is drawn. */

    int camera_follow; /* 1 = follow camera behind the car (S3a default) */
    fx32 camera_position[3]; /* m; used when camera_follow == 0 */
    fx_turn camera_yaw;      /* turn units; used when camera_follow == 0 */
    fx_turn camera_pitch;    /* turn units; used when camera_follow == 0 */
    int camera_look_at;      /* 1 = aim at camera_target instead of using
                              * yaw/pitch; camera_follow == 0 only (D-S3-38) */
    fx32 camera_target[3];   /* m; used when camera_look_at == 1 */
} vrx_render_scene;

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
void vrx_render_shutdown(void);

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