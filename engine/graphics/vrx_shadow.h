#ifndef VRX_GRAPHICS_VRX_SHADOW_H
#define VRX_GRAPHICS_VRX_SHADOW_H

/* Blob shadows (D-SHD-1): a dark patch on the ground under each car. Where it
 * lies, how large and how dark it is, for every backend; how it is drawn is
 * the backend's business. The PC darkens the pixels of the ground inside it
 * (vrx_render_set_shadows); a backend without a depth buffer can draw the
 * polygon of vrx_shadow_corners between the road and the cars.
 * Looks only. fx32, no heap, no I/O, no state. */

#include "graphics/vrx_scene.h"
#include "math/fx32.h"

typedef struct vrx_shadow {
    fx32 center[3];   /* m, on the ground */
    fx32 slope[2];    /* of the ground: dh/dx, dh/dz */
    fx32 sin_yaw, cos_yaw;        /* the car's heading */
    fx32 half_width, half_length; /* m */
    fx32 strength;    /* 0..VRX_ONE: how much of the light it takes */
} vrx_shadow;

/* How dark under a car on the ground: by day, in rain (grey light), at
 * night. */
#define VRX_SHADOW_DAY   ((fx32)36045) /* 0.55 */
#define VRX_SHADOW_RAIN  ((fx32)22938) /* 0.35 */
#define VRX_SHADOW_NIGHT ((fx32)16384) /* 0.25 */
fx32 vrx_shadow_strength(void); /* for the current weather and light */

/* A car this high above its ride height has the smallest, faintest shadow. */
#define VRX_SHADOW_HIGH_M ((fx32)(4 * 65536))

/* The shadow of a car: its position, heading and model from *car. `segment`
 * is the car's nearest track segment (vrx_race_segment), so that on a bridge
 * or under it the shadow lies on the car's own road. */
void vrx_shadow_car(vrx_shadow *out, const vrx_render_scene *car, int segment);

/* Height of the shadow's plane at x, z (m). */
fx32 vrx_shadow_height(const vrx_shadow *s, fx32 x, fx32 z);

/* The outline, an octagon round the soft edge, in order: three quads
 * 0 1 2 7, 7 2 3 6, 6 3 4 5. */
#define VRX_SHADOW_CORNERS 8
void vrx_shadow_corners(const vrx_shadow *s, fx32 out[VRX_SHADOW_CORNERS][3]);

#endif /* VRX_GRAPHICS_VRX_SHADOW_H */
