#ifndef VRX_GRAPHICS_VRX_DEBUG_VIEW_H
#define VRX_GRAPHICS_VRX_DEBUG_VIEW_H

/* Debug telemetry view (S3d, D-S3-44; spec section 14 "Debug telemetry"):
 * an overlay panel in the top-left of the framebuffer. Pure formatting of
 * the values passed in - the host measures time and owns the toggle. */

#include <stdint.h>

#include "core/vrx_sim.h"
#include "graphics/vrx_render.h"

/* Panel area (pixels); the HUD must stay outside it. */
#define VRX_DEBUG_VIEW_X 4
#define VRX_DEBUG_VIEW_Y 4
#define VRX_DEBUG_VIEW_W 372
#define VRX_DEBUG_VIEW_H 160

/* Host-measured times, microseconds. */
typedef struct vrx_debug_perf {
    uint32_t physics_us; /* one sim tick */
    uint32_t render_us;  /* render core, all stages */
    uint32_t frame_us;   /* frame to frame, vsync wait included */
} vrx_debug_perf;

/* Draw the panel over a finished frame. All pointers must be non-NULL. */
void vrx_debug_view_draw(uint8_t *framebuffer_rgb, const vrx_sim_state *sim,
                         const vrx_sim_telemetry *telemetry,
                         const vrx_debug_perf *perf,
                         const vrx_render_memory *memory);

#endif /* VRX_GRAPHICS_VRX_DEBUG_VIEW_H */
