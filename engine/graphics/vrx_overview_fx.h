#ifndef VRX_GRAPHICS_VRX_OVERVIEW_FX_H
#define VRX_GRAPHICS_VRX_OVERVIEW_FX_H

/* The whole-circuit camera of vrx_overview_camera.h in fixed point
 * (D-CAMSW-3), for the Saturn: the same fit (every road edge and barrier,
 * at road and wall-top height, the long side across the screen), to a
 * picture band given by the caller. A test keeps it with the float fit. */

#include "graphics/vrx_overview_camera.h" /* vrx_overview_style */
#include "graphics/vrx_scene.h"

/* The band the circuit must fill, in projection units: a point at view
 * space (x, y, z) is at u = x / z, w = y / z. u runs -half_u..half_u; w
 * from w_top (rows above) down to w_bottom. */
typedef struct vrx_overview_band {
    fx32 half_u, w_top, w_bottom;
} vrx_overview_band;

typedef struct vrx_overview_fx {
    int valid;        /* 0 = not fitted yet */
    int style;        /* vrx_overview_style */
    fx32 position[3]; /* m */
    fx32 target[3];   /* m, look-at point */
} vrx_overview_fx;

/* Fit to the loaded track (vrx_track_get); with none, look at the origin
 * from 150 m. Call again after loading another circuit. */
void vrx_overview_fx_fit(vrx_overview_fx *cam, int style,
                         const vrx_overview_band *band);

/* Write the camera fields of `scene` (look-at, no follow). */
void vrx_overview_fx_apply(const vrx_overview_fx *cam,
                           vrx_render_scene *scene);

#endif /* VRX_GRAPHICS_VRX_OVERVIEW_FX_H */
