/* World to screen quads (S4-4). See vrx_quads.h. */

#include "graphics/vrx_quads.h"

#include "graphics/vrx_night.h"
#include "math/fx_trig.h"

#define MAX_CORNERS 9 /* 4 + one per clip plane */

int vrx_quads_double;
/* The middle of the screen in its own pixels. */
static int g_center_x = VRX_QUADS_CENTER_X, g_center_y = VRX_QUADS_CENTER_Y;

void vrx_quads_set_double(int on)
{
    vrx_quads_double = on != 0;
    g_center_x = VRX_QUADS_CENTER_X << vrx_quads_double;
    g_center_y = VRX_QUADS_CENTER_Y << vrx_quads_double;
}

/* Half the width of the guard band at depth z. */
static inline fx32 guard_at(fx32 z)
{
    return vrx_quads_double ? 2 * z - (z >> 3) : 4 * z;
}

/* (a * b + c * d) >> 16 without range checks: the factors are a position
 * within a few km and a sine or cosine. */
static inline fx32 mul2(fx32 a, fx32 b, fx32 c, fx32 d)
{
    return (fx32)(((int64_t)a * b + (int64_t)c * d) >> 16);
}

void vrx_view_set(vrx_view *view, const vrx_render_scene *scene)
{
    fx_turn yaw = scene->camera_yaw;
    fx_turn pitch = scene->camera_pitch;
    int i;

    for (i = 0; i < 3; i++) {
        view->pos[i] = scene->camera_position[i];
    }
    if (scene->camera_look_at) {
        fx_vec3 d = { scene->camera_target[0] - view->pos[0], VRX_ZERO,
                      scene->camera_target[2] - view->pos[2] };
        yaw = fx_atan2(d.x, d.z);
        pitch = fx_atan2(scene->camera_target[1] - view->pos[1],
                         fx_vec3_len(d));
    }
    view->yaw = yaw;
    view->sin_yaw = fx_sin(yaw);
    view->cos_yaw = fx_cos(yaw);
    view->sin_pitch = fx_sin(pitch);
    view->cos_pitch = fx_cos(pitch);
    view->steep = view->sin_pitch < -45875; /* sin(44.4 deg) */
    view->far = 0;
    view->back = 0;
    view->zoom = scene->camera_zoom;
    view->zoom_cos_yaw = view->cos_yaw;
    view->zoom_sin_yaw = view->sin_yaw;
    view->zoom_cos_pitch = view->cos_pitch;
    view->zoom_sin_pitch = view->sin_pitch;
    if (scene->camera_zoom > 0) {
        view->zoom_cos_yaw = fx32_mul(view->cos_yaw, scene->camera_zoom);
        view->zoom_sin_yaw = fx32_mul(view->sin_yaw, scene->camera_zoom);
        view->zoom_cos_pitch = fx32_mul(view->cos_pitch, scene->camera_zoom);
        view->zoom_sin_pitch = fx32_mul(view->sin_pitch, scene->camera_zoom);
    }
}

int vrx_view_horizon(const vrx_view *view)
{
    int row, height = 2 * g_center_y;

    if (view->cos_pitch < 655) { /* looking straight up or down */
        return view->sin_pitch < 0 ? 0 : height;
    }
    row = g_center_y +
          (int)(fx32_div(view->zoom_sin_pitch, view->cos_pitch) *
                (int64_t)(VRX_QUADS_FOCAL_Y << vrx_quads_double) >> 16);
    return row < 0 ? 0 : row > height ? height : row;
}

int vrx_view_steep_visible(const vrx_view *view, fx32 x, fx32 z, fx32 reach)
{
    fx32 dx = x - view->pos[0], dz = z - view->pos[2];
    fx32 dy = -view->pos[1]; /* ground at 0; the margin covers relief */
    fx32 side = mul2(dx, view->cos_yaw, dz, -view->sin_yaw);
    fx32 ahead = mul2(dx, view->sin_yaw, dz, view->cos_yaw);
    fx32 depth = mul2(dy, view->sin_pitch, ahead, view->cos_pitch);
    fx32 row = mul2(dy, view->cos_pitch, ahead, -view->sin_pitch);
    fx32 margin = 2 * reach + 8 * VRX_ONE;

    side = side < 0 ? -side : side;
    row = row < 0 ? -row : row;
    /* Rows: half the height over the row focal length is under 3/4. */
    return depth > -margin && side < depth + margin &&
           row < depth - (depth >> 2) + margin;
}

/* (v * scale) >> 32, rounded to nearest: the top word plus the bit below. */
static inline int32_t scaled(fx32 v, int32_t scale)
{
    int64_t p = (int64_t)v * scale;

    return (int32_t)(p >> 32) + (int32_t)((uint32_t)p >> 31);
}

/* Screen position; scale: pixels per metre at this depth, Q16.16. */
static inline void put(vrx_view_vertex *v, fx32 x, fx32 y, int32_t scale)
{
    int32_t scale_y;

    if (vrx_quads_double) {
        scale += scale;
    }
#if VRX_QUADS_FOCAL_Y == VRX_QUADS_FOCAL
    scale_y = scale;
#else
    scale_y = scale - (scale >> 4); /* 15/16, vrx_quads.h */
#endif

    v->sx = (int16_t)(g_center_x + scaled(x, scale));
    v->sy = (int16_t)(g_center_y - scaled(y, scale_y));
}

/* Clipping rounds, so a corner may lie a hair in front of the near plane or
 * outside the guard band; the limits leave room for it. */
static void place(vrx_view_vertex *v)
{
    fx32 z = v->z < VRX_QUADS_NEAR ? VRX_QUADS_NEAR : v->z;
    int32_t rem;

    put(v, v->x, v->y, vrx_fx32_divide(VRX_QUADS_FOCAL << 16, z, &rem));
}

/* Outcode and screen position. This runs for every corner of a picture, so
 * (D-SFD-1): the division (39 cycles on the Saturn) works beside the tests,
 * and one look tells the points inside the picture, which are most of them,
 * from those that need the nine tests one by one. */
static inline void project(vrx_view_vertex *v, fx32 x, fx32 y, fx32 z)
{
    /* Half the screen height over the row focal length, rounded up: 0.7031
     * for 112 / 160 (wide: 0.7305 for 120 / 165). */
#ifdef VRX_SCREEN_WIDE
    fx32 half = (fx32)(((int64_t)z * 47872) >> 16);
#else
    fx32 half = (fx32)(((int64_t)z * 46080) >> 16);
#endif
    fx32 ax = x < 0 ? -x : x, ay = y < 0 ? -y : y;
    int32_t started = 0;
    unsigned code = 0;

    v->x = x;
    v->y = y;
    v->z = z;
    if (z >= VRX_QUADS_NEAR) {
        started = vrx_fx32_divide_start(VRX_QUADS_FOCAL << 16, z);
    }
    if (ax > z || ay > half || z < VRX_QUADS_NEAR) {
        fx32 guard = guard_at(z);

        code |= x < -z ? VRX_CODE_LEFT : 0;
        code |= x > z ? VRX_CODE_RIGHT : 0;
        code |= y > half ? VRX_CODE_ABOVE : 0;
        code |= y < -half ? VRX_CODE_BELOW : 0;
        code |= z < VRX_QUADS_NEAR ? VRX_CODE_NEAR : 0;
        code |= x < -guard ? VRX_CODE_GUARD_LEFT : 0;
        code |= x > guard ? VRX_CODE_GUARD_RIGHT : 0;
        code |= y > guard ? VRX_CODE_GUARD_ABOVE : 0;
        code |= y < -guard ? VRX_CODE_GUARD_BELOW : 0;
    }
    v->code = (uint16_t)code;
    v->light = VRX_LIGHT_UNKNOWN;
    if (!(code & VRX_CODE_CLIP)) {
        put(v, x, y, vrx_fx32_divide_end(started));
    }
}

void vrx_view_project(vrx_view_vertex *v)
{
    project(v, v->x, v->y, v->z);
}

void vrx_view_point(const vrx_view *view, fx32 x, fx32 y, fx32 z,
                    vrx_view_vertex *out)
{
    fx32 ahead;

    x -= view->pos[0];
    y -= view->pos[1];
    z -= view->pos[2];
    ahead = mul2(x, view->sin_yaw, z, view->cos_yaw);
    project(out, mul2(x, view->zoom_cos_yaw, z, -view->zoom_sin_yaw),
            mul2(y, view->zoom_cos_pitch, ahead, -view->zoom_sin_pitch),
            mul2(y, view->sin_pitch, ahead, view->cos_pitch));
}

static inline fx32 mul3(fx32 a, fx32 b, fx32 c, fx32 d, fx32 e, fx32 f)
{
    return (fx32)(((int64_t)a * b + (int64_t)c * d + (int64_t)e * f) >> 16);
}

void vrx_frame_set(vrx_frame *f, const vrx_view *view, const fx_mat3 *R,
                   const fx32 position[3])
{
    fx32 d[3];
    int i;

    for (i = 0; i < 3; i++) {
        d[i] = position[i] - view->pos[i];
    }
    for (i = 0; i < 4; i++) { /* the three axes, then the origin */
        fx32 x = i < 3 ? R->m[0][i] : d[0];
        fx32 y = i < 3 ? R->m[1][i] : d[1];
        fx32 z = i < 3 ? R->m[2][i] : d[2];
        fx32 ahead = mul2(x, view->sin_yaw, z, view->cos_yaw);

        f->m[i] = mul2(x, view->zoom_cos_yaw, z, -view->zoom_sin_yaw);
        f->m[4 + i] =
            mul2(y, view->zoom_cos_pitch, ahead, -view->zoom_sin_pitch);
        f->m[8 + i] = mul2(y, view->sin_pitch, ahead, view->cos_pitch);
    }
    f->eye.x = -mul3(d[0], R->m[0][0], d[1], R->m[1][0], d[2], R->m[2][0]);
    f->eye.y = -mul3(d[0], R->m[0][1], d[1], R->m[1][1], d[2], R->m[2][1]);
    f->eye.z = -mul3(d[0], R->m[0][2], d[1], R->m[1][2], d[2], R->m[2][2]);
}

void vrx_frame_point(const vrx_frame *f, fx32 x, fx32 y, fx32 z,
                     vrx_view_vertex *out)
{
    const fx32 p[3] = { x, y, z };
    fx32 r[3];

    vrx_fx32_transform(f->m, p, r);
    project(out, r[0], r[1], r[2]);
}

void vrx_frame_set_cm(vrx_frame *f, const vrx_view *view)
{
    const fx_mat3 R = fx_mat3_identity();
    int i;

    vrx_frame_set(f, view, &R, view->pos);
    /* Per centimetre and 16 bits finer, so whole centimetres go in. */
    for (i = 0; i < 12; i++) {
        if (i % 4 != 3) {
            f->m[i] = (fx32)((int64_t)f->m[i] * 65536 / 100);
        }
    }
}

void vrx_frame_move(vrx_frame *f, const vrx_view *view, fx32 x, fx32 y,
                    fx32 z)
{
    fx32 ahead;

    x -= view->pos[0];
    y -= view->pos[1];
    z -= view->pos[2];
    ahead = mul2(x, view->sin_yaw, z, view->cos_yaw);
    f->m[3] = mul2(x, view->zoom_cos_yaw, z, -view->zoom_sin_yaw);
    f->m[7] = mul2(y, view->zoom_cos_pitch, ahead, -view->zoom_sin_pitch);
    f->m[11] = mul2(y, view->sin_pitch, ahead, view->cos_pitch);
}

void vrx_quad_list_init(vrx_quad_list *list, vrx_quad *storage,
                        uint16_t capacity)
{
    list->quads = storage;
    list->capacity = capacity;
    list->count = 0;
    list->dropped = 0;
    list->lights = 0;
}

/* Light at a corner. Most corners belong to several quads: worked out for the
 * first and kept in the corner, which is why the const goes. Every corner is
 * a variable of the caller's (vrx_view_project wrote to it). */
unsigned vrx_view_light(const vrx_quad_list *list, const vrx_view_vertex *v)
{
    if (v->light == VRX_LIGHT_UNKNOWN) {
        ((vrx_view_vertex *)v)->light =
            (uint16_t)vrx_night_level(list->lights, v);
    }
    return v->light;
}

static int emit(vrx_quad_list *list, const vrx_view_vertex *a,
                const vrx_view_vertex *b, const vrx_view_vertex *c,
                const vrx_view_vertex *d, uint16_t color)
{
    vrx_quad *q;

    if (list->count >= list->capacity) {
        list->dropped++;
        return 0;
    }
    q = &list->quads[list->count++];
    q->v[0][0] = a->sx;
    q->v[0][1] = a->sy;
    q->v[1][0] = b->sx;
    q->v[1][1] = b->sy;
    q->v[2][0] = c->sx;
    q->v[2][1] = c->sy;
    q->v[3][0] = d->sx;
    q->v[3][1] = d->sy;
    q->color = (uint16_t)color;
    if (list->lights == 0) {
        q->light = vrx_night_unlit; /* by day too */
    } else {
        q->light = (uint16_t)(vrx_view_light(list, a) |
                              vrx_view_light(list, b) << 4 |
                              vrx_view_light(list, c) << 8 |
                              vrx_view_light(list, d) << 12);
    }
    return 1;
}

/* Signed distance to the inside of one clip plane (not normalised). */
static fx32 inside(const vrx_view_vertex *v, unsigned plane)
{
    switch (plane) {
    case VRX_CODE_NEAR:
        return v->z - VRX_QUADS_NEAR;
    case VRX_CODE_GUARD_LEFT:
        return guard_at(v->z) + v->x;
    case VRX_CODE_GUARD_RIGHT:
        return guard_at(v->z) - v->x;
    case VRX_CODE_GUARD_ABOVE:
        return guard_at(v->z) - v->y;
    default:
        return guard_at(v->z) + v->y;
    }
}

/* Where the edge from `in` (distance di >= 0) to `out` (distance do_ < 0)
 * meets the plane. Always from the inside end, so two quads sharing the edge
 * get the same point and no crack opens between them. */
static void cross(const vrx_view_vertex *in, fx32 di,
                  const vrx_view_vertex *out, fx32 do_, vrx_view_vertex *r)
{
    fx32 t = fx32_div(di, di - do_);

    r->x = in->x + (fx32)(((int64_t)(out->x - in->x) * t) >> 16);
    r->y = in->y + (fx32)(((int64_t)(out->y - in->y) * t) >> 16);
    r->z = in->z + (fx32)(((int64_t)(out->z - in->z) * t) >> 16);
    r->light = VRX_LIGHT_UNKNOWN;
}

/* Sutherland-Hodgman against one plane; returns the new corner count. */
static int clip_plane(const vrx_view_vertex *in, int n, unsigned plane,
                      vrx_view_vertex *out)
{
    int i, m = 0;

    for (i = 0; i < n; i++) {
        const vrx_view_vertex *a = &in[i];
        const vrx_view_vertex *b = &in[i + 1 < n ? i + 1 : 0];
        fx32 da = inside(a, plane), db = inside(b, plane);

        if (da >= 0) {
            out[m++] = *a;
            if (db < 0) {
                cross(a, da, b, db, &out[m++]);
            }
        } else if (db >= 0) {
            cross(b, db, a, da, &out[m++]);
        }
    }
    return m;
}

static int add_clipped(vrx_quad_list *list, const vrx_view_vertex *corner[4],
                       unsigned planes, uint16_t color)
{
    vrx_view_vertex poly[2][MAX_CORNERS + 1];
    unsigned plane;
    int cur = 0, n = 4, i, added = 0;

    for (i = 0; i < 4; i++) {
        poly[0][i] = *corner[i];
    }
    for (plane = VRX_CODE_NEAR; plane <= VRX_CODE_GUARD_BELOW; plane <<= 1) {
        if (planes & plane) {
            n = clip_plane(poly[cur], n, plane, poly[!cur]);
            cur = !cur;
            if (n < 3) {
                return 0;
            }
        }
    }
    for (i = 0; i < n; i++) {
        place(&poly[cur][i]);
    }
    for (i = 1; i + 1 < n; i += 2) {
        const vrx_view_vertex *p = poly[cur];
        const vrx_view_vertex *last = &p[i + 2 < n ? i + 2 : i + 1];

        added += emit(list, &p[0], &p[i], &p[i + 1], last, color);
    }
    return added;
}

int vrx_quad_add(vrx_quad_list *list, const vrx_view_vertex *a,
                 const vrx_view_vertex *b, const vrx_view_vertex *c,
                 const vrx_view_vertex *d, uint16_t color)
{
    unsigned any = a->code | b->code | c->code | d->code;

    if (a->code & b->code & c->code & d->code) {
        return 0; /* all corners outside the same plane */
    }
    if (any & VRX_CODE_CLIP) {
        const vrx_view_vertex *corner[4];

        corner[0] = a;
        corner[1] = b;
        corner[2] = c;
        corner[3] = d;
        return add_clipped(list, corner, any, color);
    }
    return emit(list, a, b, c, d, color);
}
