/* Whole-circuit overhead camera (D-TOP-2). See vrx_overview_camera.h. */

#include "graphics/vrx_overview_camera.h"

#include <math.h>
#include <string.h>

#include "graphics/vrx_overlay.h"
#include "world/vrx_track.h"

#define OV_PI 3.14159265f

/* Looking down this far below the horizon. Straight is not quite -90 deg
 * so the look-at direction still has a heading (the renderer derives yaw
 * from it). */
#define OV_PITCH_TILTED   (-62.0f * OV_PI / 180.0f)
#define OV_PITCH_STRAIGHT (-89.5f * OV_PI / 180.0f)

/* Barrier height counted into the fit, m: the walls must stay in view. */
#define OV_WALL_HEIGHT 1.2f

/* The picture band the circuit must fit, in the renderer's projection
 * units (screen x = W/2 + u * W/2, screen y = H/2 - v * W/2; 640x480).
 * Columns 16..624, rows 72..400: clear of the race panel (rows < 64) and
 * the driver HUD (rows >= 408) of vrx_hud.h. */
#define OV_HALF_U   0.95f
#define OV_V_TOP    ((240.0f - 72.0f) / 320.0f)
#define OV_V_BOTTOM ((240.0f - 400.0f) / 320.0f)

#define OV_ITERATIONS 12

typedef struct ov_view {
    float sy, cy, sp, cp; /* heading and pitch sines/cosines */
    float pos[3];         /* m */
} ov_view;

static fx32 to_fx(float meters)
{
    return (fx32)floorf(meters * 65536.0f + 0.5f);
}

/* The renderer's world -> view transform (vrx_render.c view_point). */
static void ov_project(const ov_view *v, const float p[3], float *u,
                       float *w, float *depth)
{
    float x = p[0] - v->pos[0];
    float y = p[1] - v->pos[1];
    float z = p[2] - v->pos[2];
    float ahead = x * v->sy + z * v->cy;
    float vx = x * v->cy - z * v->sy;
    float vy = y * v->cp - ahead * v->sp;
    float vz = y * v->sp + ahead * v->cp;

    if (vz < 0.1f) {
        vz = 0.1f;
    }
    *u = vx / vz;
    *w = vy / vz;
    *depth = vz;
}

/* Edge points of every segment, barrier included, at road and wall-top
 * height: 4 per segment, visited through a callback-free loop. */
static int ov_point(const vrx_track_segment *s, int k, float out[3])
{
    float tx = fx32_to_float(s->tangent[0]);
    float tz = fx32_to_float(s->tangent[2]);
    float half = fx32_to_float(s->width) * 0.5f + fx32_to_float(s->barrier);
    float side = (k & 1) ? half : -half;

    out[0] = fx32_to_float(s->center[0]) + tz * side;
    out[1] = fx32_to_float(s->center[1]) + ((k & 2) ? OV_WALL_HEIGHT : 0.0f);
    out[2] = fx32_to_float(s->center[2]) - tx * side;
    return 1;
}

void vrx_overview_camera_fit(vrx_overview_camera *cam, int style)
{
    const vrx_track *trk = vrx_track_get();
    const vrx_track_segment *seg = vrx_track_segments();
    int n = trk != NULL && seg != NULL ? trk->header.segment_count : 0;
    float lo[3] = { 0.0f, 0.0f, 0.0f }, hi[3] = { 0.0f, 0.0f, 0.0f };
    float yaw, pitch, dist, fwd[3], right[3], up[3], target[3];
    ov_view v;
    int i, k, it;

    memset(cam, 0, sizeof *cam);
    cam->style = style;
    for (i = 0; i < n; i++) {
        for (k = 0; k < 4; k++) {
            float p[3];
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

    /* The circuit's long side across the wide screen: look along +Z
     * when it is wider in X, else along +X. */
    yaw = (hi[0] - lo[0]) >= (hi[2] - lo[2]) ? 0.0f : 0.5f * OV_PI;
    pitch = style == VRX_OVERVIEW_STRAIGHT ? OV_PITCH_STRAIGHT
                                           : OV_PITCH_TILTED;
    v.sy = sinf(yaw);
    v.cy = cosf(yaw);
    v.sp = sinf(pitch);
    v.cp = cosf(pitch);
    fwd[0] = v.sy * v.cp;
    fwd[1] = v.sp;
    fwd[2] = v.cy * v.cp;
    right[0] = v.cy;
    right[1] = 0.0f;
    right[2] = -v.sy;
    up[0] = -v.sp * v.sy;
    up[1] = v.cp;
    up[2] = -v.sp * v.cy;

    for (k = 0; k < 3; k++) {
        target[k] = 0.5f * (lo[k] + hi[k]);
    }
    dist = n > 0 ? (hi[0] - lo[0]) + (hi[2] - lo[2]) : 150.0f;
    if (dist < 20.0f) {
        dist = 20.0f;
    }
    for (k = 0; k < 3; k++) {
        v.pos[k] = target[k] - fwd[k] * dist;
    }

    /* Fit: scale the distance to the projected size, then slide the
     * camera sideways to centre the picture. Converges in a few steps. */
    for (it = 0; it < OV_ITERATIONS && n > 0; it++) {
        float umin = 0, umax = 0, wmin = 0, wmax = 0, scale, du, dw;

        for (i = 0; i < n; i++) {
            for (k = 0; k < 4; k++) {
                float p[3], u, w, depth;

                ov_point(&seg[i], k, p);
                ov_project(&v, p, &u, &w, &depth);
                if ((i == 0 && k == 0) || u < umin) { umin = u; }
                if ((i == 0 && k == 0) || u > umax) { umax = u; }
                if ((i == 0 && k == 0) || w < wmin) { wmin = w; }
                if ((i == 0 && k == 0) || w > wmax) { wmax = w; }
            }
        }
        scale = (umax - umin) / (2.0f * OV_HALF_U);
        if ((wmax - wmin) / (OV_V_TOP - OV_V_BOTTOM) > scale) {
            scale = (wmax - wmin) / (OV_V_TOP - OV_V_BOTTOM);
        }
        du = 0.5f * (umin + umax);
        dw = 0.5f * (wmin + wmax) - 0.5f * (OV_V_TOP + OV_V_BOTTOM);
        for (k = 0; k < 3; k++) {
            v.pos[k] += (right[k] * du + up[k] * dw) * dist;
            target[k] = v.pos[k] + fwd[k] * dist;
        }
        dist *= scale;
        for (k = 0; k < 3; k++) {
            v.pos[k] = target[k] - fwd[k] * dist;
        }
    }

    for (k = 0; k < 3; k++) {
        cam->position[k] = to_fx(v.pos[k]);
        cam->target[k] = to_fx(v.pos[k] + fwd[k] * dist);
        cam->view[4 + k] = v.pos[k];
    }
    cam->view[0] = v.sy;
    cam->view[1] = v.cy;
    cam->view[2] = v.sp;
    cam->view[3] = v.cp;
    cam->valid = 1;
}

int vrx_overview_camera_project(const vrx_overview_camera *cam,
                                const fx32 pos[3], int *x, int *y)
{
    ov_view v;
    float p[3], u, w, depth;
    int k;

    v.sy = cam->view[0];
    v.cy = cam->view[1];
    v.sp = cam->view[2];
    v.cp = cam->view[3];
    for (k = 0; k < 3; k++) {
        v.pos[k] = cam->view[4 + k];
        p[k] = fx32_to_float(pos[k]);
    }
    ov_project(&v, p, &u, &w, &depth);
    *x = (int)floorf(VRX_RENDER_WIDTH * 0.5f * (1.0f + u) + 0.5f);
    *y = (int)floorf(VRX_RENDER_HEIGHT * 0.5f - w * VRX_RENDER_WIDTH * 0.5f +
                     0.5f);
    return cam->valid && depth > 0.1f;
}

void vrx_overview_marker_draw(uint8_t *framebuffer_rgb,
                              const vrx_overview_camera *cam,
                              const fx32 pos[3])
{
    static const vrx_rgb ink = { 255, 230, 40 };
    static const vrx_rgb shadow = { 0, 0, 0 };
    int x, y, w, row;

    if (!vrx_overview_camera_project(cam, pos, &x, &y)) {
        return;
    }
    /* A pointer (rows 6..9 above the car) under the label. */
    for (row = 0; row < 4; row++) {
        vrx_overlay_rect(framebuffer_rgb, x - row - 1, y - 7 - row,
                         2 * row + 3, 1, shadow);
        vrx_overlay_rect(framebuffer_rgb, x - row, y - 6 - row,
                         2 * row + 1, 1, ink);
    }
    w = vrx_overlay_text_width("YOU", 1);
    vrx_overlay_text(framebuffer_rgb, x - w / 2 + 1, y - 18, 1, shadow,
                     "YOU");
    vrx_overlay_text(framebuffer_rgb, x - w / 2, y - 19, 1, ink, "YOU");
}

void vrx_overview_camera_apply(const vrx_overview_camera *cam,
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
