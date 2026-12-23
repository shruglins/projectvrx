#ifndef VRX_GRAPHICS_VRX_NIGHT_PIXELS_H
#define VRX_GRAPHICS_VRX_NIGHT_PIXELS_H

/* Night light per pixel, for the PC renderer (D-NGT-2). The picture is drawn
 * in its daytime colours with the distance of every pixel beside it; then one
 * pass over it works out the light of each pixel (vrx_night.h). Float: looks
 * only, the Saturn does not build this file. */

#include <stdint.h>

/* Distance of a pixel: VRX_NIGHT_NEAR over the metres along the view
 * direction, at least 1; fine near the camera, coarse where no light comes.
 * 0 = nothing drawn there: ground below the horizon, sky above it.
 * VRX_NIGHT_GLOW = something that keeps its colour (lamps, the lights of the
 * cars). */
#define VRX_NIGHT_NEAR 32767.0f /* 0.5 m */
#define VRX_NIGHT_GLOW 65535u

typedef struct vrx_night_camera {
    float pos[3]; /* m */
    float sin_yaw, cos_yaw, sin_pitch, cos_pitch;
    float zoom;
    float ground; /* height of the ground plane, m */
} vrx_night_camera;

/* Turn the picture (RGB888, width x height, focal length half the width)
 * into its night version, stars included. After vrx_night_cars. */
void vrx_night_pixels(uint8_t *fb, const uint16_t *depth, int width, int height,
                      const vrx_night_camera *camera);

#endif /* VRX_GRAPHICS_VRX_NIGHT_PIXELS_H */
