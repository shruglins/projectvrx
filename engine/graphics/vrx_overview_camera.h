#ifndef VRX_GRAPHICS_VRX_OVERVIEW_CAMERA_H
#define VRX_GRAPHICS_VRX_OVERVIEW_CAMERA_H

/* Whole-circuit overhead camera (PC experiment, D-TOP-2): one fixed view
 * that shows the entire loaded circuit at once, in the style of an
 * overhead stadium racer. It does not move with the cars, so it is
 * computed once per circuit from the track singleton, then copied into
 * every scene. Reads world data, never sim state. No SDL, no I/O.
 *
 * The view is fitted to the picture band between the race panel and the
 * driver HUD (vrx_hud.h), with the circuit's long side across the screen.
 * The chase camera (vrx_camera.h) is untouched; the platform picks one. */

#include "graphics/vrx_scene.h"

typedef enum vrx_overview_style {
    VRX_OVERVIEW_TILTED = 0,   /* looks down at 62 deg from the south:
                                * walls, bridge and tunnel read as 3D */
    VRX_OVERVIEW_STRAIGHT = 1, /* looks straight down: a flat map */
    VRX_OVERVIEW_STYLE_COUNT = 2
} vrx_overview_style;

typedef struct vrx_overview_camera {
    int valid;          /* 0 = not fitted yet */
    int style;          /* vrx_overview_style it was fitted for */
    fx32 position[3];   /* m */
    fx32 target[3];     /* m, look-at point */
    float view[7];      /* projection for markers: heading and pitch
                         * sine/cosine, then the position in m */
} vrx_overview_camera;

/* Fit the camera to the loaded track (vrx_track_get). With no track the
 * camera looks at the origin from 150 m up. Call again after loading
 * another circuit. */
void vrx_overview_camera_fit(vrx_overview_camera *cam, int style);

/* Write the camera fields of `scene` (look-at, no follow). */
void vrx_overview_camera_apply(const vrx_overview_camera *cam,
                               vrx_render_scene *scene);

/* Screen pixel of world point `pos` (m) under this camera, as the renderer
 * projects it (640x480). Returns 0 for a point behind the camera. */
int vrx_overview_camera_project(const vrx_overview_camera *cam,
                                const fx32 pos[3], int *x, int *y);

/* The cars are small from up here: draw "YOU" and a pointer just above
 * the player's car at `pos`, over a finished frame (after the HUD). */
void vrx_overview_marker_draw(uint8_t *framebuffer_rgb,
                              const vrx_overview_camera *cam,
                              const fx32 pos[3]);

#endif /* VRX_GRAPHICS_VRX_OVERVIEW_CAMERA_H */
