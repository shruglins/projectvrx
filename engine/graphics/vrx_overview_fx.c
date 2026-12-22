/* Fixed-point whole-circuit camera (D-CAMSW-3). See vrx_overview_fx.h; the
 * float original and its reasons are in vrx_overview_camera.c. */

#include "graphics/vrx_overview_fx.h"

#include <string.h>

#include "math/fx_trig.h"
#include "world/vrx_track.h"

#define OV_PITCH_TILTED   ((fx_turn)(65536 - 11287)) /* -62 degrees */
#define OV_PITCH_STRAIGHT ((fx_turn)(65536 - 16293)) /* -89.5 degrees */
#define OV_WALL_HEIGHT    ((fx32)78643)              /* 1.2 m */
#define OV_NEAR           ((fx32)6554)               /* 0.1 m */
#define OV_ITERATIONS     12

typedef struct ov_view {
    fx32 sy, cy, sp, cp;
    fx32 pos[3];
} ov_view;

static inline fx32 mul(fx32 a, fx32 b)
{
    return (fx32)(((int64_t)a * b) >> 16);
}

static void ov_point(const vrx_track_segment *s, int k, fx32 out[3])
{
    fx32 half = s->width / 2 + s->barrier;
    fx32 side = (k & 1) ? half : -half;

    out[0] = s->center[0] + mul(s->tangent[2], side);
    out[1] = s->center[1] + ((k & 2) ? OV_WALL_HEIGHT : 0);
    out[2] = s->center[2] - mul(s->tangent[0], side);
}

static void ov_project(const ov_view *v, const fx32 p[3], fx32 *u, fx32 *w)
{
    fx32 x = p[0] - v->pos[0];
    fx32 y = p[1] - v->pos[1];
    fx32 z = p[2] - v->pos[2];
    fx32 ahead = mul(x, v->sy) + mul(z, v->cy);
    fx32 vx = mul(x, v->cy) - mul(z, v->sy);
    fx32 vy = mul(y, v->cp) - mul(ahead, v->sp);
    fx32 vz = mul(y, v->sp) + mul(ahead, v->cp);

    vz = vz < OV_NEAR ? OV_NEAR : vz;
    *u = fx32_div(vx, vz);
    *w = fx32_div(vy, vz);
}

void vrx_overview_fx_fit(vrx_overview_fx *cam, int style,
                         const vrx_overview_band *band)
{
    const vrx_track *trk = vrx_track_get();
    const vrx_track_segment *seg = vrx_track_segments();
    int n = trk != NULL && seg != NULL ? trk->header.segment_count : 0;
    fx32 lo[3] = { 0, 0, 0 }, hi[3] = { 0, 0, 0 };
    fx32 fwd[3], right[3], up[3], target[3], dist;
    fx_turn pitch;
    ov_view v;
    int i, k, it;

    memset(cam, 0, sizeof *cam);
    cam->style = style;
    for (i = 0; i < n; i++) {
        for (k = 0; k < 4; k++) {
            fx32 p[3];
            int a;

            ov_point(&seg[i], k, p);
            for (a = 0; a < 3; a++) {
                if ((i == 0 && k == 0) || p[a] < lo[a]) {
                    lo[a] = p[a];
                }
                if ((i == 0 && k == 0) || p[a] > hi[a]) {
                    hi[a] = p[a];
                }
            }
        }
    }
    /* The long side across the screen. */
    v.sy = (hi[0] - lo[0]) >= (hi[2] - lo[2]) ? 0 : VRX_ONE;
    v.cy = v.sy == 0 ? VRX_ONE : 0;
    pitch = style == VRX_OVERVIEW_STRAIGHT ? OV_PITCH_STRAIGHT
                                           : OV_PITCH_TILTED;
    v.sp = fx_sin(pitch);
    v.cp = fx_cos(pitch);
    fwd[0] = mul(v.sy, v.cp);
    fwd[1] = v.sp;
    fwd[2] = mul(v.cy, v.cp);
    right[0] = v.cy;
    right[1] = 0;
    right[2] = -v.sy;
    up[0] = -mul(v.sp, v.sy);
    up[1] = v.cp;
    up[2] = -mul(v.sp, v.cy);

    for (k = 0; k < 3; k++) {
        target[k] = lo[k] / 2 + hi[k] / 2;
    }
    dist = n > 0 ? (hi[0] - lo[0]) + (hi[2] - lo[2]) : 150 * VRX_ONE;
    dist = dist < 20 * VRX_ONE ? 20 * VRX_ONE : dist;
    for (k = 0; k < 3; k++) {
        v.pos[k] = target[k] - mul(fwd[k], dist);
    }
    for (it = 0; it < OV_ITERATIONS && n > 0; it++) {
        fx32 umin = 0, umax = 0, wmin = 0, wmax = 0, scale, scale_w, du, dw;

        for (i = 0; i < n; i++) {
            for (k = 0; k < 4; k++) {
                fx32 p[3], u, w;
                int first = i == 0 && k == 0;

                ov_point(&seg[i], k, p);
                ov_project(&v, p, &u, &w);
                umin = first || u < umin ? u : umin;
                umax = first || u > umax ? u : umax;
                wmin = first || w < wmin ? w : wmin;
                wmax = first || w > wmax ? w : wmax;
            }
        }
        scale = fx32_div(umax - umin, 2 * band->half_u);
        scale_w = fx32_div(wmax - wmin, band->w_top - band->w_bottom);
        scale = scale_w > scale ? scale_w : scale;
        du = umin / 2 + umax / 2;
        dw = wmin / 2 + wmax / 2 - (band->w_top / 2 + band->w_bottom / 2);
        for (k = 0; k < 3; k++) {
            v.pos[k] += mul(mul(right[k], du) + mul(up[k], dw), dist);
            target[k] = v.pos[k] + mul(fwd[k], dist);
        }
        dist = mul(dist, scale);
        for (k = 0; k < 3; k++) {
            v.pos[k] = target[k] - mul(fwd[k], dist);
        }
    }
    for (k = 0; k < 3; k++) {
        cam->position[k] = v.pos[k];
        cam->target[k] = target[k];
    }
    cam->valid = 1;
}

void vrx_overview_fx_apply(const vrx_overview_fx *cam,
                           vrx_render_scene *scene)
{
    int k;

    scene->camera_follow = 0;
    scene->camera_zoom = 0;
    scene->camera_look_at = 1;
    scene->camera_yaw = 0;
    scene->camera_pitch = 0;
    for (k = 0; k < 3; k++) {
        scene->camera_position[k] = cam->position[k];
        scene->camera_target[k] = cam->target[k];
    }
}
