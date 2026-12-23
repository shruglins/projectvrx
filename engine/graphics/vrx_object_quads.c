/* Cars and scenery as quads (S4-6). See vrx_object_quads.h. */

#include "graphics/vrx_object_quads.h"

#include <stddef.h>
#include <string.h>

#include "core/vrx_prof.h"
#include "graphics/vrx_car_models.h"
#include "graphics/vrx_night.h"
#include "graphics/vrx_prop_quads.h"
#include "graphics/vrx_road_quads.h"
#include "graphics/vrx_shadow.h"
#include "math/fx_mat3.h"
#include "math/fx_trig.h"
#include "physics/vrx_physics.h"
#include "world/vrx_raised.h"
#include "world/vrx_scenery.h"
#include "world/vrx_track.h"

#define CM(x) ((fx32)((x) * 65536 / 100)) /* whole centimetres */

static inline fx32 dot3(fx32 a, fx32 b, fx32 c, fx32 d, fx32 e, fx32 f)
{
    return (fx32)(((int64_t)a * b + (int64_t)c * d + (int64_t)e * f) >> 16);
}

typedef struct box {
    fx32 x0, x1, y0, y1, z0, z1;
} box;

/* The faces of a box that face the camera. They never overlap each other. */
static void add_box(vrx_quad_list *list, const vrx_frame *f, const box *b,
                    vrx_color color)
{
    vrx_view_vertex v[8];
    int i;

    for (i = 0; i < 8; i++) {
        vrx_frame_point(f, i & 1 ? b->x1 : b->x0, i & 2 ? b->y1 : b->y0,
                    i & 4 ? b->z1 : b->z0, &v[i]);
    }
    if (f->eye.x < b->x0) {
        vrx_quad_add(list, &v[0], &v[2], &v[6], &v[4], color);
    } else if (f->eye.x > b->x1) {
        vrx_quad_add(list, &v[1], &v[3], &v[7], &v[5], color);
    }
    if (f->eye.y < b->y0) {
        vrx_quad_add(list, &v[0], &v[1], &v[5], &v[4], color);
    } else if (f->eye.y > b->y1) {
        vrx_quad_add(list, &v[2], &v[3], &v[7], &v[6], color);
    }
    if (f->eye.z < b->z0) {
        vrx_quad_add(list, &v[0], &v[1], &v[3], &v[2], color);
    } else if (f->eye.z > b->z1) {
        vrx_quad_add(list, &v[4], &v[5], &v[7], &v[6], color);
    }
}

/* ---- Car (shapes: vrx_car_models.h) ---------------------------------- */

#define WHEEL_R    CM(30) /* the saloons' (spin rate reference) */

/* One car being drawn: its frame, colour and light. */
typedef struct car_draw {
    const vrx_frame *f;
    const vrx_car_model *model;
    int id; /* vrx_car_model_id, for vrx_car_model_wheel */
    vrx_color body;
    int shading;
    int braking;   /* tail lights lit */
    fx32 light[3]; /* vrx_light_dir in body space */
    int no_wheels; /* a car far away at night */
    int lit;       /* night: use level[], see car_light */
    uint16_t level[4];
} car_draw;

/* Point of the car -> view space and screen. */
static inline void car_point(const car_draw *c, fx32 x, fx32 y, fx32 z,
                             vrx_view_vertex *out)
{
    vrx_frame_point(c->f, x, y, z, out);
    if (c->lit) {
        out->light = c->level[(x > 0) + 2 * (z > 0)];
    }
}

/* A car in the light of another takes it at its four corners, not at every
 * point: it is all lower than where the light fades (VRX_NIGHT_LOW_M). */
static void car_light(const vrx_quad_list *list, car_draw *c)
{
    int i;

    for (i = 0; i < 4; i++) {
        vrx_view_vertex v;

        vrx_frame_point(c->f, i & 1 ? CM(80) : -CM(80), 0,
                        i & 2 ? CM(200) : -CM(200), &v);
        c->level[i] = (uint16_t)vrx_night_level(list->lights, &v);
    }
    c->lit = 1;
}

/* Colour word of a face with unit normal (nx, ny, nz), body space. */
static uint16_t shade(const car_draw *c, vrx_color color, fx32 nx, fx32 ny,
                      fx32 nz)
{
    if (!c->shading) {
        return (uint16_t)color;
    }
    return VRX_COLOR_WORD(color, vrx_shade_level(dot3(
                                     nx, c->light[0], ny, c->light[1], nz,
                                     c->light[2])));
}

/* Colour word of a face or decal of a car part. */
static uint16_t role_shade(const car_draw *c, int role, const fx_vec3 *n)
{
    if (vrx_car_role_lit(role, c->braking)) {
        return (uint16_t)VRX_COLOR_BRAKE_LIGHT;
    }
    return shade(c, vrx_car_role_color(role, c->body), n->x, n->y, n->z);
}

void vrx_car_spin_update(vrx_car_spin *spin, const vrx_render_scene *scene)
{
    uint32_t ticks = scene->sim_tick - spin->tick;
    int w;

    if (scene->sim_tick < spin->tick) { /* the simulation was reset */
        memset(spin, 0, sizeof *spin);
        ticks = 0;
    }
    spin->tick = scene->sim_tick;
    for (w = 0; w < 4; w++) {
        /* 1 m/s for one tick = 1 / (60 * 2 pi * 0.30) turn = 579.46 turn
         * units, here times 256; scaled for another radius. */
        int64_t step = ((int64_t)scene->wheel_speed[w] * 148343) >> 8;
        vrx_car_wheel_geom g;

        vrx_car_model_wheel(scene->car_model, w, &g);
        if (g.radius != WHEEL_R) {
            step = step * WHEEL_R / g.radius;
        }
        spin->phase[w] += (uint32_t)step * ticks;
    }
}

/* Hexagonal prism, axle along x, steered about y; size, mount and travel
 * from vrx_car_model_wheel. A saloon wheel on the camera's side is drawn
 * after the lower body, so with WHEEL_CUT its inner face is the body side
 * (x = +-VRX_CAR_LOWER_HALF_WIDTH): only the part outside the body is drawn
 * (D-CAR-8). Steered, a corner may dip a little into the body. A buggy's
 * wheel (WHEEL_EXPOSED) is drawn whole, its inner cap too when the camera
 * is low enough to see it under the tub (D-BUG-20). */
enum { WHEEL_FULL = 0, WHEEL_CUT = 1, WHEEL_EXPOSED = 2 };

/* Colour of an end of the wheel: the right one (x up) or the left one. */
static uint16_t wheel_cap_color(const car_draw *c, int right, fx32 cs,
                                fx32 sn)
{
    return right ? shade(c, VRX_COLOR_TYRE, cs, 0, -sn)
                 : shade(c, VRX_COLOR_TYRE, -cs, 0, sn);
}

static void add_wheel(vrx_quad_list *list, const car_draw *c,
                      const vrx_render_scene *scene,
                      const vrx_car_spin *spin, int w, int mode)
{
    const vrx_frame *f = c->f;
    vrx_view_vertex v[2][6];
    fx32 ry[6], rz[6];
    fx_turn steer = w < 2 ? (fx_turn)scene->car_steer : 0;
    fx32 cs = fx_cos(steer), sn = fx_sin(steer);
    fx32 length = scene->wheel_suspension[w];
    fx32 ex, ey, ez, cy, r, half, seen, unit;
    unsigned tread = 0, corners = 0; /* sides that show, their corners */
    int cap = -1; /* the end that shows: 0 left, 1 right */
    vrx_car_wheel_geom g;
    fx_vec3 mount;
    int k, s;

    if (c->no_wheels) {
        return;
    }
    vrx_car_model_wheel(c->id, w, &g);
    mount = g.mount;
    r = g.radius;
    half = g.half_width;
    length = length < g.sus_min   ? g.sus_min
             : length > g.sus_max ? g.sus_max
                                  : length;
    cy = mount.y - (length - r);
    /* A side is seen when eye . m > m . m, m = middle of the side,
     * |m| = R cos 30 degrees; doubled: 1.5 R^2 (0.135 for R = 0.30). Its
     * unit normal is 2m / (sqrt 3 R): 1.9245 for R = 0.30. */
    seen = fx32_mul(r, r) * 3 / 2;
    unit = r == WHEEL_R ? 126123
                        : (fx32)(65536000000000LL /
                                 (17320508LL *
                                  (((int64_t)r * 100 + 32768) >> 16)));

    /* The camera from the wheel: which faces can it see? */
    ex = dot3(f->eye.x - mount.x, cs, f->eye.z - mount.z, -sn, 0, 0);
    ez = dot3(f->eye.x - mount.x, sn, f->eye.z - mount.z, cs, 0, 0);
    ey = f->eye.y - cy;

    for (k = 0; k < 3; k++) {
        fx_turn a = (fx_turn)((spin->phase[w] >> 16) + (unsigned)k * 10923u);

        ry[k] = fx32_mul(fx_cos(a), r);
        rz[k] = fx32_mul(fx_sin(a), r);
        ry[k + 3] = -ry[k];
        rz[k + 3] = -rz[k];
    }
    for (k = 0; k < 6; k++) {
        int n = k < 5 ? k + 1 : 0;

        if (dot3(ey, ry[k] + ry[n], ez, rz[k] + rz[n], 0, 0) > seen) {
            tread |= 1u << k;
            corners |= 1u << k | 1u << n;
        }
    }
    /* The outer cap; a saloon's inner one faces the lower body, 1 cm away,
     * and shows at most a sliver under the car. */
    if (((w & 1) ? ex > half : ex < -half) ||
        (mode == WHEEL_EXPOSED && f->eye.y < 0 &&
         ((w & 1) ? ex < -half : ex > half))) {
        cap = ex > 0;
    }
    /* Only the corners of faces that show are projected. */
    for (s = 0; s < 2; s++) {
        unsigned need = s == cap ? 63u : corners;
        fx32 lx = s ? half : -half;

        if (mode == WHEEL_CUT && (mount.x > 0) == (s == 0)) { /* inner */
            lx = mount.x > 0 ? VRX_CAR_LOWER_HALF_WIDTH - mount.x
                             : -VRX_CAR_LOWER_HALF_WIDTH - mount.x;
        }
        for (k = 0; k < 6; k++) {
            if (need & 1u << k) {
                car_point(c, mount.x + dot3(lx, cs, rz[k], sn, 0, 0),
                          cy + ry[k],
                          mount.z + dot3(rz[k], cs, lx, -sn, 0, 0),
                          &v[s][k]);
            }
        }
    }
    for (k = 0; k < 6; k++) {
        int n = k < 5 ? k + 1 : 0;

        if (tread & 1u << k) {
            fx32 ny = fx32_mul(ry[k] + ry[n], unit);
            fx32 nz = fx32_mul(rz[k] + rz[n], unit);

            vrx_quad_add(list, &v[0][k], &v[0][n], &v[1][n], &v[1][k],
                         shade(c, VRX_COLOR_TYRE, fx32_mul(nz, sn), ny,
                               fx32_mul(nz, cs)));
        }
    }
    if (cap >= 0) {
        const vrx_view_vertex *q = v[cap];
        uint16_t color = wheel_cap_color(c, cap, cs, sn);

        vrx_quad_add(list, &q[0], &q[1], &q[2], &q[3], color);
        vrx_quad_add(list, &q[0], &q[3], &q[4], &q[5], color);
    }
}

/* Night: the lights that reach something around this point (view space). */
static int reach_around(vrx_quad_list *list, const vrx_view *view, fx32 x,
                        fx32 z, fx32 r, int owner)
{
    fx32 rx = view->zoom > 0 ? fx32_mul(r, view->zoom) : r;

    return vrx_night_reach(list, x - rx, x + rx, z - r, z + r, owner);
}

/* The faces of one convex part that face the camera, with their decals.
 * Only the corners of those faces are projected. */
static void add_part(vrx_quad_list *list, const car_draw *c, int index)
{
    const vrx_car_part *p = &c->model->part[index];
    const fx_vec3 *eye = &c->f->eye;
    vrx_view_vertex v[VRX_CAR_MAX_PART_VERTS];
    uint32_t done = 0;
    int i, k;

    for (i = 0; i < p->face_count; i++) {
        const vrx_car_face *face = &p->face[i];

        if (face->role == VRX_CAR_ROLE_HIDDEN ||
            dot3(face->n.x, eye->x, face->n.y, eye->y, face->n.z, eye->z) <=
                face->d) {
            continue;
        }
        for (k = 0; k < 4; k++) {
            unsigned j = face->v[k];

            if (!(done & (1u << j))) {
                car_point(c, p->vert[j].x, p->vert[j].y, p->vert[j].z, &v[j]);
                done |= 1u << j;
            }
        }
        vrx_quad_add(list, &v[face->v[0]], &v[face->v[1]], &v[face->v[2]],
                     &v[face->v[3]],
                     role_shade(c, face->role, &face->n));
        for (k = 0; k < face->decal_count; k++) {
            const vrx_car_decal *d = &c->model->decal[face->decal_first + k];
            vrx_view_vertex dv[4];
            int m;

            for (m = 0; m < 4; m++) {
                car_point(c, d->p[m].x, d->p[m].y, d->p[m].z, &dv[m]);
            }
            vrx_quad_add(list, &dv[0], &dv[1], &dv[2], &dv[3],
                         role_shade(c, d->role, &face->n));
        }
    }
}

/* Lower body and the wheels. The planes x = +-VRX_CAR_LOWER_HALF_WIDTH (the
 * body sides) and z = 0 give the order (D-CAR-8). */
static void add_lower(vrx_quad_list *list, const car_draw *c,
                      const vrx_render_scene *scene,
                      const vrx_car_spin *spin)
{
    const fx_vec3 *eye = &c->f->eye;
    int first = eye->z > 0 ? 2 : 0; /* rear wheels first seen from ahead */
    int side, i;

    for (side = 0; side < 2; side++) { /* wheels beyond the body */
        fx32 out = side ? eye->x : -eye->x;

        for (i = 0; i < 2 && out <= VRX_CAR_LOWER_HALF_WIDTH; i++) {
            add_wheel(list, c, scene, spin, (first ^ (i * 2)) + side, 0);
        }
    }
    add_part(list, c, VRX_CAR_PART_LOWER);
    for (side = 0; side < 2; side++) { /* wheels on the camera's side */
        fx32 out = side ? eye->x : -eye->x;

        for (i = 0; i < 2 && out > VRX_CAR_LOWER_HALF_WIDTH; i++) {
            add_wheel(list, c, scene, spin, (first ^ (i * 2)) + side, 1);
        }
    }
}

/* The door mirrors: before the cabin, but the one on the camera's own side
 * of its plane after it. */
static void add_mirrors(vrx_quad_list *list, const car_draw *c, int near_side)
{
    int first = c->model->mirror_part, side;

    for (side = 0; first != 0 && side < 2; side++) {
        fx32 out = side ? c->f->eye.x : -c->f->eye.x;

        if ((out > VRX_CAR_MIRROR_PLANE) == near_side) {
            add_part(list, c, first + side);
        }
    }
}

/* Upper body and the top parts: plane y = belt_y, and between two top
 * parts the plane z = top_split_z. */
static void add_upper(vrx_quad_list *list, const car_draw *c)
{
    const vrx_car_model *m = c->model;
    const fx_vec3 *eye = &c->f->eye;
    int above = eye->y > m->belt_y;
    int far_top = VRX_CAR_PART_TOP, near_top = VRX_CAR_PART_TOP + 1;
    int two_tops = (m->mirror_part ? m->mirror_part : m->part_count) > 3;

    if (two_tops && eye->z < m->top_split_z) {
        far_top = VRX_CAR_PART_TOP + 1;
        near_top = VRX_CAR_PART_TOP;
    }
    if (above) {
        add_part(list, c, VRX_CAR_PART_UPPER);
    }
    add_mirrors(list, c, 0);
    add_part(list, c, far_top);
    if (two_tops) {
        add_part(list, c, near_top);
    }
    add_mirrors(list, c, 1);
    if (!above) {
        add_part(list, c, VRX_CAR_PART_UPPER);
    }
}

/* ---- Buggy layout (D-BUG-20): planes in vrx_car_models.h ---- */

/* One wheel and the fender over it: the fender's bottom (its profile point
 * 0) between them. */
static void add_buggy_corner(vrx_quad_list *list, const car_draw *c,
                             const vrx_render_scene *scene,
                             const vrx_car_spin *spin, int w)
{
    int fender = VRX_CAR_BUGGY_FENDER + w;

    if (c->f->eye.y > c->model->part[fender].vert[0].y) {
        add_wheel(list, c, scene, spin, w, WHEEL_EXPOSED);
        add_part(list, c, fender);
    } else {
        add_part(list, c, fender);
        add_wheel(list, c, scene, spin, w, WHEEL_EXPOSED);
    }
}

/* Both corners of one side (0 left, 1 right): the far one first, split by
 * z = axle_z. */
static void add_buggy_side(vrx_quad_list *list, const car_draw *c,
                           const vrx_render_scene *scene,
                           const vrx_car_spin *spin, int side)
{
    int first = c->f->eye.z > c->model->axle_z ? 2 : 0;

    add_buggy_corner(list, c, scene, spin, first + side);
    add_buggy_corner(list, c, scene, spin, (first ^ 2) + side);
}

/* The tub and the top over it: y = belt_y. */
static void add_buggy_centre(vrx_quad_list *list, const car_draw *c)
{
    if (c->f->eye.y > c->model->belt_y) {
        add_part(list, c, VRX_CAR_BUGGY_TUB);
        add_part(list, c, VRX_CAR_BUGGY_TOP);
    } else {
        add_part(list, c, VRX_CAR_BUGGY_TOP);
        add_part(list, c, VRX_CAR_BUGGY_TUB);
    }
}

static void add_buggy(vrx_quad_list *list, const car_draw *c,
                      const vrx_render_scene *scene,
                      const vrx_car_spin *spin)
{
    const fx_vec3 *eye = &c->f->eye;
    fx32 sx = c->model->side_x;
    int front = eye->z > c->model->bumper_z;

    if (!front) {
        add_part(list, c, VRX_CAR_BUGGY_BUMPER);
    }
    /* The sides beyond the planes x = +-side_x first, the camera's own side
     * last; from between the planes the tub last. */
    if (eye->x > sx) {
        add_buggy_side(list, c, scene, spin, 0);
        add_buggy_centre(list, c);
        add_buggy_side(list, c, scene, spin, 1);
    } else if (eye->x < -sx) {
        add_buggy_side(list, c, scene, spin, 1);
        add_buggy_centre(list, c);
        add_buggy_side(list, c, scene, spin, 0);
    } else {
        add_buggy_side(list, c, scene, spin, 0);
        add_buggy_side(list, c, scene, spin, 1);
        add_buggy_centre(list, c);
    }
    if (front) {
        add_part(list, c, VRX_CAR_BUGGY_BUMPER);
    }
}

void vrx_car_quads_add(vrx_quad_list *list, const vrx_view *view,
                       const vrx_render_scene *scene,
                       const vrx_car_spin *spin)
{
    vrx_car_quads_add_color(list, view, scene, spin, VRX_COLOR_CAR);
}

/* Far away (view->far, D-CAMSW-4): the roof outline, one quad. */
static void car_far(vrx_quad_list *list, const vrx_view *view,
                    const vrx_render_scene *scene, vrx_color color)
{
    static const int8_t corner[4][2] = {
        { -1, -1 }, { 1, -1 }, { 1, 1 }, { -1, 1 }
    };
    fx32 s = fx_sin(scene->car_yaw), c = fx_cos(scene->car_yaw);
    vrx_view_vertex v[4];
    int k;

    for (k = 0; k < 4; k++) {
        fx32 x = corner[k][0] * CM(90), z = corner[k][1] * CM(220);

        vrx_view_point(view, scene->car_position[0] + fx32_mul(x, c) +
                                 fx32_mul(z, s),
                       scene->car_position[1] + CM(60),
                       scene->car_position[2] - fx32_mul(x, s) +
                           fx32_mul(z, c),
                       &v[k]);
    }
    vrx_quad_add(list, &v[0], &v[1], &v[2], &v[3], color);
}

/* Night: black wheels on a nearly black road from here on. */
#define DARK_WHEELS ((fx32)(12 * 65536))
#define LIT_WHEELS  ((fx32)(24 * 65536))

/* owner: the number of the car, whose own headlights do not light it. */
static void car_quads(vrx_quad_list *list, const vrx_view *view,
                      const vrx_render_scene *scene,
                      const vrx_car_spin *spin, vrx_color color, int owner)
{
    fx_mat3 R = fx_mat3_from_euler(scene->car_yaw, scene->car_pitch,
                                   scene->car_roll);
    const fx_vec3 *L = &vrx_light_dir;
    car_draw c;
    vrx_frame f;
    int i;

    vrx_frame_set(&f, view, &R, scene->car_position);
    if (f.m[11] < -4 * VRX_ONE) {
        return; /* behind the camera */
    }
    c.f = &f;
    c.no_wheels = 0;
    c.lit = 0;
    if (vrx_night_on) {
        int lights = reach_around(list, view, f.m[3], f.m[11], 3 * VRX_ONE,
                                  owner);

        c.no_wheels = f.m[11] > (lights == 0 ? DARK_WHEELS : LIT_WHEELS);
        if (lights != 0) {
            car_light(list, &c);
        }
    }
    c.model = vrx_car_model_get(scene->car_model);
    c.id = scene->car_model;
    c.body = color;
    c.shading = scene->flat_shading;
    c.braking = scene->car_braking;
    for (i = 0; i < 3; i++) {
        c.light[i] = dot3(R.m[0][i], L->x, R.m[1][i], L->y, R.m[2][i], L->z);
    }

    /* Everything below fender_y, then above it; reversed when the camera
     * is lower. */
    if (c.model->layout == VRX_CAR_LAYOUT_BUGGY) {
        add_buggy(list, &c, scene, spin);
    } else if (f.eye.y > c.model->fender_y) {
        add_lower(list, &c, scene, spin);
        add_upper(list, &c);
    } else {
        add_upper(list, &c);
        add_lower(list, &c, scene, spin);
    }
}

static void car_add(vrx_quad_list *list, const vrx_view *view,
                    const vrx_render_scene *scene, const vrx_car_spin *spin,
                    vrx_color color, int owner)
{
    int prof = vrx_prof_enter(VRX_PROF_CARS);

    if (view->far) {
        vrx_night_reach_all(list);
        car_far(list, view, scene, color);
    } else {
        car_quads(list, view, scene, spin, color, owner);
    }
    vrx_prof_leave(prof);
}

void vrx_car_quads_add_color(vrx_quad_list *list, const vrx_view *view,
                             const vrx_render_scene *scene,
                             const vrx_car_spin *spin, vrx_color color)
{
    car_add(list, view, scene, spin, color,
            color >= VRX_COLOR_OPPONENT &&
                    color < VRX_COLOR_OPPONENT + VRX_SCENE_MAX_OPPONENTS
                ? (int)(color - VRX_COLOR_OPPONENT) + 1
                : 0);
}

static const vrx_car_looks *g_looks;

void vrx_object_quads_set_looks(const vrx_car_looks *looks)
{
    g_looks = looks;
}

/* The shadow (vrx_shadow.h) goes right before its car: with the car's place
 * in the order it is over the road, a raised one too. From SHADOW_FAR on
 * only the middle one of its three quads. */
#define SHADOW_FAR ((fx32)(20 * 65536))

static void shadow_add(vrx_quad_list *list, const vrx_view *view,
                       const vrx_render_scene *scene, int segment)
{
    static const uint8_t face[3][4] = {
        { 7, 2, 3, 6 }, { 0, 1, 2, 7 }, { 6, 3, 4, 5 }
    };
    fx32 corner[VRX_SHADOW_CORNERS][3];
    vrx_view_vertex v[VRX_SHADOW_CORNERS];
    vrx_shadow shadow;
    int i, faces;

    vrx_view_point(view, scene->car_position[0], scene->car_position[1],
                   scene->car_position[2], &v[0]);
    if (v[0].z < -4 * VRX_ONE) {
        return;
    }
    faces = v[0].z > SHADOW_FAR ? 1 : 3;
    vrx_shadow_car(&shadow, scene, segment);
    vrx_shadow_corners(&shadow, corner);
    for (i = 0; i < VRX_SHADOW_CORNERS; i++) {
        if (faces == 3 || i == 7 || i == 2 || i == 3 || i == 6) {
            vrx_view_point(view, corner[i][0], corner[i][1], corner[i][2],
                           &v[i]);
        }
    }
    for (i = 0; i < faces; i++) {
        vrx_quad_add(list, &v[face[i][0]], &v[face[i][1]], &v[face[i][2]],
                     &v[face[i][3]],
                     (uint16_t)(VRX_COLOR_MENU_BLACK | VRX_COLOR_MESH));
    }
}

/* Car k of the picture: 0 = the scene's. */
static void car_look(vrx_quad_list *list, const vrx_view *view,
                     const vrx_render_scene *scene, const vrx_car_spin *spin,
                     int k)
{
    unsigned color = g_looks != NULL ? g_looks->color[k]
                     : k == 0        ? VRX_COLOR_CAR
                                     : VRX_COLOR_OPPONENT + (unsigned)k - 1u;
    int first;

    /* The road is as good as black at night. */
    if (g_looks != NULL && g_looks->segment[k] >= 0 && !view->far &&
        !vrx_night_on) {
        shadow_add(list, view, scene, g_looks->segment[k]);
    }
    first = list->count;
    car_add(list, view, scene, spin, VRX_COLOR_BASE(color), k);
    for (; (color & VRX_COLOR_MESH) != 0 && first < list->count; first++) {
        list->quads[first].color |= VRX_COLOR_MESH;
    }
}

/* ---- Depth sorting --------------------------------------------------- */

enum { ITEM_PANEL, ITEM_TREE, ITEM_PROP, ITEM_GANTRY, ITEM_CAR, ITEM_LAMP };

typedef struct item {
    int16_t next;
    uint8_t type, length; /* length: posts to the panel's far end */
    uint8_t side;
    uint16_t index;
} item;

#define MAX_ITEMS \
    (2 * VRX_SCENERY_MAX_POSTS + VRX_SCENERY_MAX_TREES + 8 + \
     VRX_SCENE_MAX_OPPONENTS + VRX_NIGHT_MAX_LAMPS + VRX_PROPS_MAX)
#define BUCKETS   256 /* 1 m of depth each; the rest shares the last one */

typedef struct post_view {
    vrx_view_vertex foot, top;
} post_view;

static item g_items[MAX_ITEMS];
static int g_item_count;
/* Groups drawn one after the other: behind the raised road (or everything,
 * on a circuit without one), under its bridge, in front of it. */
enum { GROUP_BEHIND, GROUP_UNDER, GROUP_FRONT, GROUP_COUNT };
static int g_car_group; /* the player's car; -1 = on the raised road */
/* Per group: [0] is drawn before the car, [1] after it. */
static int16_t g_bucket[GROUP_COUNT][2][BUCKETS];
static uint8_t g_bucket_top[GROUP_COUNT][2]; /* highest one in use */
static post_view g_posts[2][VRX_SCENERY_MAX_POSTS];

static const vrx_render_scene *g_opp_scene;
static const vrx_car_spin *g_opp_spin;
static int g_opp_count;
static fx32 g_opp_depth[VRX_SCENE_MAX_OPPONENTS];
static uint8_t g_opp_shows[VRX_SCENE_MAX_OPPONENTS]; /* opponents_find */
static vrx_cars_apart *g_apart; /* the cars are drawn elsewhere */

void vrx_object_quads_set_opponents(const vrx_render_scene *cars,
                                    const vrx_car_spin *spins, int count)
{
    g_opp_scene = cars;
    g_opp_spin = spins;
    g_opp_count = cars == NULL || spins == NULL || count < 0 ? 0
                  : count > VRX_SCENE_MAX_OPPONENTS ? VRX_SCENE_MAX_OPPONENTS
                                                    : count;
}

/* Leave a gap for the car if they are drawn apart. */
static int leave_gap(const vrx_quad_list *list, int car)
{
    if (g_apart == NULL) {
        return 0;
    }
    g_apart->gap[g_apart->gaps].at = list->count;
    g_apart->gap[g_apart->gaps].car = (uint16_t)car;
    g_apart->gaps++;
    return 1;
}

static void draw_player(vrx_quad_list *list, const vrx_view *view,
                        const vrx_render_scene *scene,
                        const vrx_car_spin *spin)
{
    if (!leave_gap(list, 0)) {
        car_look(list, view, scene, spin, 0);
    }
}

static void draw_opponent(vrx_quad_list *list, const vrx_view *view, int k)
{
    if (leave_gap(list, k + 1)) {
        return;
    }
    car_look(list, view, &g_opp_scene[k], &g_opp_spin[k], k + 1);
}

static void add_item(int group, int after_car, fx32 depth, int type, int side,
                     int index, int length)
{
    int after = after_car && group == g_car_group;
    int16_t *bucket = g_bucket[group][after];
    int slot = depth < 0 ? 0 : depth >> 16;
    item *it = &g_items[g_item_count];

    slot = slot < BUCKETS ? slot : BUCKETS - 1;
    if (slot > g_bucket_top[group][after]) {
        g_bucket_top[group][after] = (uint8_t)slot;
    }
    it->type = (uint8_t)type;
    it->side = (uint8_t)side;
    it->length = (uint8_t)length;
    it->index = (uint16_t)index;
    it->next = bucket[slot];
    bucket[slot] = (int16_t)g_item_count++;
}

/* ---- Large scenery (vrx_props.h, D-SCN-1) ----------------------------- */

/* A prop is long, so its depth alone does not say what it hides. It is drawn
 * as if it stood at its far end; what it can hide and is nearer than that
 * moves behind it. */
typedef struct seen_prop {
    vrx_prop_watch watch;
    fx32 near_depth, far_depth;
    uint16_t index;
    uint8_t after, group; /* after the player's car */
} seen_prop;

static seen_prop g_seen[VRX_PROPS_MAX];
static int g_seen_count;

/* Depth at which to draw something at (x, z): behind the props that hide
 * it. *after: whether it comes after the player's car. */
static fx32 behind_props(fx32 x, fx32 z, fx32 depth, int *after)
{
    fx32 at = depth;
    int i;

    for (i = 0; i < g_seen_count; i++) {
        const seen_prop *s = &g_seen[i];

        if (depth > s->near_depth && at < s->far_depth + VRX_ONE &&
            vrx_prop_watch_hides(&s->watch, x, z)) {
            at = s->far_depth + VRX_ONE;
            *after = *after && s->after;
        }
    }
    return at;
}

/* ---- Scenery (shapes: vrx_render.c, D-S3-47) ------------------------- */

#define PANEL_HEIGHT CM(80)
#define WALL_GAP CM(30)    /* tunnel wall to the road above, as on the PC */
#define CAR_REACH CM(250)  /* centre of a car to its ends */
#define GANTRY_PARTS 5 /* two legs, three pieces of beam */
#define SINGLE_POSTS 12 /* drawn one by one this far from the car */

/* Barrier posts (D-S5-27). Every post of the circuit is looked at for every
 * picture, most of them out of view, so this is done in two steps: first
 * the two turns about the vertical, enough to tell that a post is far
 * outside, then the rest, with the parts that are the same for all posts
 * worked out once. Same numbers as vrx_view_point and vrx_view_project. */
typedef struct post_setup {
    int64_t y_cos, y_sin; /* camera height, turned by the pitch */
    fx32 top_y, top_z;    /* foot to top of a post */
    fx32 slack;           /* more than height and pitch can move depth by */
    fx32 far;             /* not drawn from here on (vrx_night_far) */
    int can_be_behind;
    int relief;           /* posts at their own height, some are walls */
} post_setup;

enum { POST_LEFT = 1, POST_RIGHT = 2, POST_BEHIND = 4, POST_FAR = 8 };

static void posts_setup(const vrx_view *view, post_setup *s,
                        const vrx_raised *raised)
{
    fx32 y = -view->pos[1];
    fx32 sn = view->sin_pitch < 0 ? -view->sin_pitch : view->sin_pitch;

    s->y_cos = (int64_t)y * view->zoom_cos_pitch;
    s->y_sin = (int64_t)y * view->sin_pitch;
    s->top_y = fx32_mul(PANEL_HEIGHT, view->zoom_cos_pitch);
    s->top_z = fx32_mul(PANEL_HEIGHT, view->sin_pitch);
    s->slack = (y < 0 ? -y : y) + VRX_ONE;
    s->far = view->steep ? INT32_MAX : vrx_night_far();
    s->relief = vrx_track_has_relief();
    if (s->relief) {
        s->slack += raised != NULL ? raised->highest : 8 * VRX_ONE;
    }
    s->can_be_behind = sn < view->cos_pitch; /* pitch under 45 degrees */
}

/* First step: foot.x, and in foot.z the distance ahead. Returns the planes
 * that the whole post is certainly outside of. Two posts outside the same
 * plane have no visible panel between them. */
static int post_turn(const vrx_view *view, const post_setup *s,
                     const vrx_scenery_point *p, post_view *out)
{
    fx32 x = p->x - view->pos[0], z = p->z - view->pos[2];
    fx32 side = dot3(x, view->zoom_cos_yaw, z, -view->zoom_sin_yaw, 0, 0);
    fx32 ahead = dot3(x, view->sin_yaw, z, view->cos_yaw, 0, 0);
    fx32 reach = (ahead > 0 ? ahead : 0) + s->slack; /* depth at most */

    out->foot.x = side;
    out->foot.z = ahead;
    return (side < -reach ? POST_LEFT : side > reach ? POST_RIGHT : 0) |
           (ahead < -s->slack && s->can_be_behind ? POST_BEHIND : 0) |
           (ahead > s->far ? POST_FAR : 0);
}

/* Second step. */
static void post_finish(const vrx_view *view, const post_setup *s,
                        const vrx_scenery *scn, int side, int i)
{
    post_view *out = &g_posts[side][i];
    fx32 ahead = out->foot.z;
    fx32 top_y = s->top_y, top_z = s->top_z;

    if (s->relief) {
        fx32 y = scn->post[side][i].y - view->pos[1];
        fx32 wall = scn->post_top[side][i];

        out->foot.y = dot3(y, view->zoom_cos_pitch, ahead,
                           -view->zoom_sin_pitch, 0, 0);
        out->foot.z = dot3(y, view->sin_pitch, ahead, view->cos_pitch, 0, 0);
        if (wall != 0) {
            wall -= scn->post[side][i].y + WALL_GAP;
            top_y = fx32_mul(wall, view->zoom_cos_pitch);
            top_z = fx32_mul(wall, view->sin_pitch);
        }
    } else {
        out->foot.y =
            (fx32)((s->y_cos - (int64_t)ahead * view->zoom_sin_pitch) >> 16);
        out->foot.z =
            (fx32)((s->y_sin + (int64_t)ahead * view->cos_pitch) >> 16);
    }
    vrx_view_project(&out->foot);
    out->top.x = out->foot.x;
    out->top.y = out->foot.y + top_y;
    out->top.z = out->foot.z + top_z;
    vrx_view_project(&out->top);
}

/* The raised road and the camera (vrx_raised.h). */
typedef struct raised_view {
    const vrx_raised *r; /* NULL = none */
    int sides;           /* that the camera is beyond */
    fx32 along;          /* of the camera */
    int under;           /* the camera is below the bridge */
    int near_side;       /* barrier towards the camera, -1 = between them */
} raised_view;

/* Height of the road of block k, continued straight, at `along`. */
static fx32 block_height(const vrx_raised *r, int k, fx32 along)
{
    fx32 rise = r->height[k + 1] - r->height[k];

    return r->height[k] + (fx32)((int64_t)rise * (along - r->along[k]) /
                                 (r->along[k + 1] - r->along[k]));
}

static void raised_set(raised_view *rv, const vrx_view *view)
{
    const vrx_raised *r = vrx_raised_get();
    fx32 across;

    memset(rv, 0, sizeof *rv);
    rv->r = r;
    rv->near_side = -1;
    if (r == NULL) {
        return;
    }
    vrx_raised_place(r, view->pos[0], view->pos[2], &rv->along, &across);
    rv->sides = vrx_raised_sides(r, rv->along, across);
    if (rv->sides == 0) {
        int k = vrx_raised_block(r, rv->along);

        rv->under = view->pos[1] < block_height(r, k, rv->along);
    }
    rv->near_side = rv->sides & VRX_RAISED_LEFT    ? 0
                    : rv->sides & VRX_RAISED_RIGHT ? 1
                                                   : -1;
}

/* Something beyond these sides of the raised road. */
static int group_of(const raised_view *rv, int sides)
{
    return rv->r == NULL       ? GROUP_BEHIND
           : sides == 0        ? GROUP_UNDER
           : sides & rv->sides ? GROUP_FRONT
                               : GROUP_BEHIND;
}

/* The block of the raised road a car is on, or -1 and its group. A car
 * stands on several blocks: the one nearest to the camera counts, so that no
 * road is drawn over it. */
static int car_block(const raised_view *rv, const fx32 p[3], int *group)
{
    const vrx_raised *r = rv->r;
    fx32 along, across, gap;
    int sides, k;

    *group = GROUP_BEHIND;
    if (r == NULL) {
        return -1;
    }
    vrx_raised_place(r, p[0], p[2], &along, &across);
    gap = rv->along - along;
    along += gap > CAR_REACH ? CAR_REACH : gap < -CAR_REACH ? -CAR_REACH : gap;
    sides = vrx_raised_sides(r, along, across);
    if (sides == 0) {
        k = vrx_raised_block(r, along);
        if (p[1] > r->height[k] / 2) {
            return k;
        }
    }
    *group = group_of(rv, sides);
    return -1;
}

/* Which side of the line a -> b is (x, z) on? */
static int side_of(const vrx_scenery_point *a, const vrx_scenery_point *b,
                   fx32 x, fx32 z)
{
    return (int64_t)(b->x - a->x) * (z - a->z) >
           (int64_t)(b->z - a->z) * (x - a->x);
}

static void collect_panel(const vrx_scenery *scn, const vrx_view *view,
                          const vrx_render_scene *scene, fx32 car_depth,
                          int group, int side, int i, int length)
{
    int n = scn->post_count;
    int j = i + length < n ? i + length : i + length - n;
    const post_view *a = &g_posts[side][i], *b = &g_posts[side][j];
    fx32 za = a->foot.z, zb = b->foot.z;
    fx32 depth = (za >> 1) + (zb >> 1);
    int after = depth < car_depth;

    if ((a->foot.code & a->top.code & b->foot.code & b->top.code) ||
        vrx_night_hides(za < zb ? za : zb)) {
        return;
    }
    /* Beside the car the depth of a long panel says little. It hides the car
     * only if it stands between the car and the camera. */
    if ((za < zb ? za : zb) < car_depth + 4 * VRX_ONE &&
        (za > zb ? za : zb) > car_depth - 4 * VRX_ONE) {
        const vrx_scenery_point *pa = &scn->post[side][i];
        const vrx_scenery_point *pb = &scn->post[side][j];

        after = side_of(pa, pb, scene->car_position[0],
                        scene->car_position[2]) !=
                side_of(pa, pb, view->pos[0], view->pos[2]);
    }
    if (g_seen_count > 0) {
        const vrx_scenery_point *pa = &scn->post[side][i];
        const vrx_scenery_point *pb = &scn->post[side][j];

        depth = behind_props((pa->x >> 1) + (pb->x >> 1),
                             (pa->z >> 1) + (pb->z >> 1), depth, &after);
    }
    add_item(group, after, depth, ITEM_PANEL, side, i, length);
}

static void collect_barrier(const vrx_scenery *scn, const vrx_view *view,
                            const vrx_render_scene *scene, fx32 car_depth,
                            const raised_view *rv, int near_post)
{
    static uint8_t outside[VRX_SCENERY_MAX_POSTS]; /* planes */
    static uint8_t done[VRX_SCENERY_MAX_POSTS];
    post_setup setup;
    int n = scn->post_count;
    int side, i, d;
    /* Can the two panels from post i on be in the picture, going by the road
     * there? Most of the circuit is told apart by this alone. */
    static uint8_t maybe[VRX_SCENERY_MAX_POSTS];
    const uint8_t *seen = vrx_road_quads_seen(view);
    int segments = vrx_track_get()->header.segment_count;
    int per_post = segments / n;

    posts_setup(view, &setup, rv->r);
    for (i = 0; i < n; i += 2) {
        int from = i * per_post, to = from + 2 * per_post;

        to = i + 2 < n ? to : segments - 1;
        maybe[i] = seen[from / VRX_ROAD_CHUNK] | seen[to / VRX_ROAD_CHUNK];
    }
    for (side = 0; side < 2; side++) {
        const uint8_t *ok = scn->post_ok[side];
        const uint8_t *sides = rv->r != NULL ? rv->r->panel[side] : NULL;
        const fx32 *top = scn->post_top[side];

        for (i = 0; i < n; i += 2) {
            if (!maybe[i] && !maybe[i > 0 ? i - 2 : (n - 1) & ~1]) {
                continue;
            }
            outside[i] = (uint8_t)post_turn(view, &setup,
                                            &scn->post[side][i],
                                            &g_posts[side][i]);
            done[i] = 0;
        }
        /* Panels change colour every two, so a pair can be one quad. Near
         * the car they stay single, to keep the bends round. */
        for (i = 0; i + 1 < n; i += 2) {
            int end = i + 2 < n ? i + 2 : 0;
            int group = GROUP_BEHIND, group2 = GROUP_BEHIND, pair;

            if (!maybe[i]) {
                continue;
            }
            if (sides != NULL) {
                if (sides[i] & VRX_RAISED_PART) {
                    continue; /* draw_raised */
                }
                group = group_of(rv, sides[i]);
                group2 = group_of(rv, sides[i + 1]);
            }
            d = i > near_post ? i - near_post : near_post - i;
            d = d > n / 2 ? n - d : d;
            /* Far away (D-CAMSW-4) every pair is one quad. */
            pair = (d > SINGLE_POSTS || view->far) && ok[i] &&
                   ok[i + 1] && ok[end] && group == group2 &&
                   !top[i] == !top[i + 1] && !top[i] == !top[end];
            if ((outside[i] & outside[end]) && pair) {
                continue; /* collect_panel would drop it */
            }
            if (!done[i]) {
                post_finish(view, &setup, scn, side, i);
                done[i] = 1;
            }
            if (!done[end]) {
                post_finish(view, &setup, scn, side, end);
                done[end] = 1;
            }
            if (pair) {
                collect_panel(scn, view, scene, car_depth, group, side, i, 2);
                continue;
            }
            if (!ok[i + 1]) {
                continue; /* both panels touch it */
            }
            (void)post_turn(view, &setup, &scn->post[side][i + 1],
                            &g_posts[side][i + 1]);
            post_finish(view, &setup, scn, side, i + 1);
            if (ok[i]) {
                collect_panel(scn, view, scene, car_depth, group, side, i, 1);
            }
            if (ok[end]) {
                collect_panel(scn, view, scene, car_depth, group2, side, i + 1,
                              1);
            }
        }
    }
}

static void draw_panel(vrx_quad_list *list, const vrx_scenery *scn,
                       int side, int i, int length)
{
    int n = scn->post_count;
    int j = i + length < n ? i + length : i + length - n;
    const post_view *a = &g_posts[side][i];
    const post_view *b = &g_posts[side][j];

    if (vrx_night_on) {
        vrx_night_reach_quad(list, &a->foot, &b->foot, &b->top, &a->top, 0);
    }
    vrx_quad_add(list, &a->foot, &b->foot, &b->top, &a->top,
                 scn->post_top[side][i] != 0 || scn->post_top[side][j] != 0
                     ? VRX_COLOR_CONCRETE
                 : (i >> 1) & 1 ? VRX_COLOR_BARRIER_WHITE
                                : VRX_COLOR_BARRIER_RED);
}

/* Trunk turned to the camera, crown as a pyramid with four sides. */
static void draw_tree(vrx_quad_list *list, const vrx_view *view,
                      const vrx_scenery_tree *t)
{
    static const int8_t corner[4][2] = {
        { -1, -1 }, { 1, -1 }, { 1, 1 }, { -1, 1 }
    };
    static const int8_t normal[4][2] = {
        { 0, -1 }, { 1, 0 }, { 0, 1 }, { -1, 0 }
    };
    const fx32 r = 69511; /* 1.5 m * 0.7071 */
    fx32 half = view->zoom > 0 ? fx32_mul(CM(15), view->zoom) : CM(15);
    fx32 h = t->height;
    fx32 low = h * 3 / 10, high = h - low;
    vrx_view_vertex v[4], apex, trunk[4];
    int leaf = t->autumn ? VRX_COLOR_AUTUMN + t->autumn - 1 : VRX_COLOR_LEAF;
    int dark = t->autumn ? VRX_COLOR_AUTUMN_DARK + t->autumn - 1
                         : VRX_COLOR_LEAF_DARK;
    int k;

    if (vrx_night_on) {
        vrx_view_point(view, t->x, 0, t->z, &v[0]);
        reach_around(list, view, v[0].x, v[0].z, 4 * VRX_ONE,
                     VRX_NIGHT_NOBODY);
    }
    if (view->far) {
        /* Far away (D-CAMSW-4): the crown as one square, from above. */
        for (k = 0; k < 4; k++) {
            vrx_view_point(view, t->x + corner[k][0] * r, h / 2,
                           t->z + corner[k][1] * r, &v[k]);
        }
        vrx_quad_add(list, &v[0], &v[1], &v[2], &v[3],
                     (uint16_t)leaf);
        return;
    }
    vrx_view_point(view, t->x, 0, t->z, &trunk[0]);
    vrx_view_point(view, t->x, h * 2 / 5, t->z, &trunk[3]);
    trunk[1] = trunk[0];
    trunk[2] = trunk[3];
    trunk[0].x -= half;
    trunk[3].x -= half;
    trunk[1].x += half;
    trunk[2].x += half;
    for (k = 0; k < 4; k++) {
        vrx_view_project(&trunk[k]);
        vrx_view_point(view, t->x + corner[k][0] * r, low,
                       t->z + corner[k][1] * r, &v[k]);
    }
    vrx_quad_add(list, &trunk[0], &trunk[1], &trunk[2], &trunk[3],
                 VRX_COLOR_TRUNK);
    vrx_view_point(view, t->x, h, t->z, &apex);
    for (k = 0; k < 4; k++) {
        /* Outside the sloping plane of this side? */
        fx32 out = normal[k][0] * (view->pos[0] - t->x) +
                   normal[k][1] * (view->pos[2] - t->z);

        if ((int64_t)(out - r) * high + (int64_t)(view->pos[1] - low) * r >
            0) {
            vrx_quad_add(list, &v[k], &v[(k + 1) & 3], &apex, &apex,
                         (uint16_t)(k & 1 ? dark : leaf));
        }
    }
}

/* Street lamp (night races, D-NGT-4): the post turned to the camera, and the
 * arm over the road, all of it bright. */
static void draw_lamp(vrx_quad_list *list, const vrx_view *view, int index)
{
    const vrx_night_lamp *l;
    fx32 half = view->zoom > 0 ? fx32_mul(CM(10), view->zoom) : CM(10);
    vrx_view_vertex v[4];
    int i;

    (void)vrx_night_lamps(&l);
    l += index;
    vrx_view_point(view, l->foot[0], l->foot[1], l->foot[2], &v[0]);
    vrx_view_point(view, l->foot[0], l->foot[1] + VRX_NIGHT_POST_M,
                   l->foot[2], &v[3]);
    v[1] = v[0];
    v[2] = v[3];
    v[0].x -= half;
    v[3].x -= half;
    v[1].x += half;
    v[2].x += half;
    for (i = 0; i < 4; i++) {
        vrx_view_project(&v[i]);
    }
    vrx_quad_add(list, &v[0], &v[1], &v[2], &v[3], VRX_COLOR_GANTRY);
    for (i = 0; i < 4; i++) {
        fx32 y = l->foot[1] + VRX_NIGHT_POST_M - (i < 2 ? CM(25) : 0);

        if (i == 0 || i == 3) {
            vrx_view_point(view, l->foot[0], y, l->foot[2], &v[i]);
        } else {
            vrx_view_point(view, l->head[0], y, l->head[1], &v[i]);
        }
    }
    vrx_quad_add(list, &v[0], &v[1], &v[2], &v[3], VRX_COLOR_LAMP);
}

/* The gantry's own frame: x from the left leg to the right one. */
static int gantry_frame(const vrx_scenery *scn, const vrx_view *view,
                        vrx_frame *f, fx32 *length)
{
    fx_mat3 R = fx_mat3_identity();
    fx_vec3 d = { scn->gantry[1].x - scn->gantry[0].x, VRX_ZERO,
                  scn->gantry[1].z - scn->gantry[0].z };
    fx32 origin[3];

    *length = fx_vec3_normalize(&d);
    if (*length <= VRX_ONE) {
        return 0;
    }
    R.m[0][0] = d.x;
    R.m[2][0] = d.z;
    R.m[0][2] = -d.z;
    R.m[2][2] = d.x;
    origin[0] = scn->gantry[0].x;
    origin[1] = 0;
    origin[2] = scn->gantry[0].z;
    vrx_frame_set(f, view, &R, origin);
    return 1;
}

static void gantry_box(int part, fx32 length, box *b)
{
    b->y0 = part < 2 ? 0 : 6 * VRX_ONE;
    b->y1 = part < 2 ? 6 * VRX_ONE : 7 * VRX_ONE;
    b->z0 = -CM(20);
    b->z1 = CM(20);
    b->x0 = part == 0 ? -CM(40) : part == 1 ? length : length / 3 * (part - 2);
    b->x1 = part == 0   ? 0
            : part == 1 ? length + CM(40)
                        : length / 3 * (part - 1);
}

/* Night: the lights that reach a prop. Mountains and most of the others are
 * out of every light, and then their corners cost nothing. */
static void reach_prop(vrx_quad_list *list, const vrx_view *view,
                       const vrx_prop *p)
{
    vrx_view_vertex middle;

    vrx_view_point(view, p->x, 0, p->z, &middle);
    reach_around(list, view, middle.x, middle.z, p->reach, VRX_NIGHT_NOBODY);
}

static void draw_bucket_list(vrx_quad_list *list, const vrx_view *view,
                             const vrx_scenery *scn, const vrx_frame *gantry,
                             fx32 gantry_length, int group, int after)
{
    const int16_t *bucket = g_bucket[group][after];
    vrx_frame cm;
    int slot, i;

    if (g_seen_count > 0) {
        vrx_frame_set_cm(&cm, view);
    }
    for (slot = g_bucket_top[group][after]; slot >= 0; slot--) {
        for (i = bucket[slot]; i >= 0; i = g_items[i].next) {
            const item *it = &g_items[i];
            box b;

            if (vrx_night_on && it->type >= ITEM_GANTRY) {
                vrx_night_reach_all(list); /* the others choose their own */
            }
            switch (it->type) {
            case ITEM_PANEL:
                draw_panel(list, scn, it->side, it->index, it->length);
                break;
            case ITEM_TREE:
                draw_tree(list, view, &scn->tree[it->index]);
                break;
            case ITEM_PROP:
                if (vrx_night_on) {
                    reach_prop(list, view, &scn->props->prop[it->index]);
                }
                vrx_prop_quads_add(list, view, &cm, scn->props, it->index);
                break;
            case ITEM_CAR:
                draw_opponent(list, view, it->index);
                break;
            case ITEM_LAMP:
                draw_lamp(list, view, it->index);
                break;
            default:
                gantry_box(it->index, gantry_length, &b);
                add_box(list, gantry, &b,
                        it->index < 2 ? VRX_COLOR_GANTRY
                                      : VRX_COLOR_GANTRY_BEAM);
                break;
            }
        }
    }
}

/* Depth of a ground point in front of the camera, and whether something
 * within `reach` metres of it can be in view. */
static int depth_of(const vrx_view *view, fx32 x, fx32 z, fx32 reach,
                    fx32 *depth)
{
    fx32 dx = x - view->pos[0], dz = z - view->pos[2];
    fx32 side = dot3(dx, view->cos_yaw, dz, -view->sin_yaw, 0, 0);
    fx32 ahead = dot3(dx, view->sin_yaw, dz, view->cos_yaw, 0, 0);

    *depth = dot3(-view->pos[1], view->sin_pitch, ahead, view->cos_pitch, 0,
                  0);
    if (view->steep) {
        /* Top-down cameras (D-CAMSW-2): below and behind show too. */
        return vrx_view_steep_visible(view, x, z, reach);
    }
    side = side < 0 ? -side : side;
    /* 90 degree view: side <= depth, with the camera pitched a little. */
    return ahead > -reach && side - reach * 2 < ahead + (ahead >> 4);
}

/* The props that can be in view. */
static void find_props(const vrx_scenery *scn, const vrx_view *view,
                       const vrx_render_scene *scene, fx32 car_depth,
                       const raised_view *rv)
{
    int i;

    g_seen_count = 0;
    for (i = 0; scn->props != NULL && i < scn->props->count; i++) {
        const vrx_prop *p = &scn->props->prop[i];
        seen_prop *s = &g_seen[g_seen_count];
        fx32 depth, along, across, reach;

        if ((p->kind == VRX_PROP_TUNNEL && view->steep) ||
            !depth_of(view, p->x, p->z, p->reach, &depth)) {
            continue; /* seen from above a tunnel would hide its road */
        }
        along = dot3(view->sin_yaw, p->front[0] * 4, view->cos_yaw,
                     p->front[1] * 4, 0, 0);
        across = dot3(view->sin_yaw, p->front[1] * 4, view->cos_yaw,
                      -p->front[0] * 4, 0, 0);
        reach = fx32_mul(along < 0 ? -along : along, p->half_depth) +
                fx32_mul(across < 0 ? -across : across, p->half_width);
        vrx_prop_watch_set(&s->watch, p, view->pos);
        s->index = (uint16_t)i;
        s->near_depth = depth - reach;
        s->far_depth = depth + reach;
        s->group = GROUP_BEHIND;
        if (p->kind == VRX_PROP_BACKDROP) {
            s->near_depth = s->far_depth = BUCKETS * VRX_ONE;
        } else if (rv->r != NULL) {
            vrx_raised_place(rv->r, p->x, p->z, &along, &across);
            s->group = (uint8_t)group_of(
                rv, vrx_raised_sides(rv->r, along, across));
        }
        s->after = (uint8_t)(s->near_depth < car_depth &&
                             (s->far_depth < car_depth ||
                              vrx_prop_watch_hides(
                                  &s->watch, scene->car_position[0],
                                  scene->car_position[2])));
        g_seen_count++;
    }
}

/* ---- Hill crests (D-SW-8) --------------------------------------------- */

/* Cars are drawn after the road, so one beyond the top of a hill would
 * show through it (barriers do too, but hiding them cost more than the few
 * pixels it saved). Walking the road ahead of the car, every
 * point that rises above all before it (seen from the camera) is a crest:
 * it hides a car further away in its direction, across the road and its
 * barriers, whose roof is lower as seen from the camera. The walk starts again
 * where the road has turned 30 degrees, so a crest only stands in front of
 * its own straight. Circuits with relief and no bridge, chase views only. */
#define CREST_WALK   256 /* segments ahead */
#define CREST_STEP   4
#define CREST_MAX    12
#define CREST_COS30  56756 /* 0.866 */
#define CREST_SLACK  CM(1) /* per metre of distance: not at the horizon */
#define CAR_ROOF     CM(90) /* body position to roof */

typedef struct crest {
    fx32 ahead; /* m in front of the camera */
    fx32 slope; /* rise over distance from the camera */
    fx32 lo, hi; /* side over distance, left and right end */
} crest;

static crest g_crests[CREST_MAX];
static int g_crest_count;
static fx32 g_crest_nearest; /* smallest ahead of them */

static void crests_find(const vrx_view *view, int near_segment)
{
    const vrx_track *trk = vrx_track_get();
    const vrx_track_segment *segs = vrx_track_segments();
    fx32 best = 0, ax = 0, az = 0;
    int have = 0, rising = 0, count, k;

    g_crest_count = 0;
    if (trk == NULL || view->steep || view->far || !vrx_track_has_relief()) {
        return;
    }
    {
        /* A road on a bridge is no hill: what is under it shows (the
         * figure 8 keeps its own order, D-S5-30). */
        const vrx_raised *r = vrx_raised_get();

        if (r != NULL && r->open_first <= r->open_last) {
            return;
        }
    }
    count = trk->header.segment_count;
    for (k = 0; k < CREST_WALK && k < count / 2; k += CREST_STEP) {
        const vrx_track_segment *s =
            &segs[(near_segment + (view->back ? count - k : k)) % count];
        fx32 dx = s->center[0] - view->pos[0], dz = s->center[2] - view->pos[2];
        fx32 ahead = dot3(dx, view->sin_yaw, dz, view->cos_yaw, 0, 0);
        fx32 side, slope, half;

        if (have && dot3(s->tangent[0], ax, s->tangent[2], az, 0, 0) <
                        CREST_COS30) {
            have = 0; /* the road has turned: a new straight */
            rising = 0;
        }
        if (ahead < 2 * VRX_ONE) {
            continue;
        }
        slope = fx32_div(s->center[1] - view->pos[1], ahead);
        if (have && slope <= best) {
            rising = 0;
            continue;
        }
        if (!have) {
            ax = s->tangent[0];
            az = s->tangent[2];
        }
        have = 1;
        best = slope;
        if (rising) {
            g_crest_count--; /* the road goes on up: the last was no top */
        }
        rising = 1;
        if (g_crest_count == CREST_MAX) {
            /* Keep the newest: it is the highest on this straight. */
            memmove(&g_crests[0], &g_crests[1],
                    sizeof g_crests[0] * (CREST_MAX - 1));
            g_crest_count--;
        }
        side = dot3(dx, view->cos_yaw, dz, -view->sin_yaw, 0, 0);
        half = (s->width >> 1) + s->barrier;
        if (g_crest_count == 0 || ahead < g_crest_nearest) {
            g_crest_nearest = ahead;
        }
        g_crests[g_crest_count].ahead = ahead;
        g_crests[g_crest_count].slope = slope;
        g_crests[g_crest_count].lo = fx32_div(side - half, ahead);
        g_crests[g_crest_count].hi = fx32_div(side + half, ahead);
        g_crest_count++;
    }
}

/* 1 when a point at x, z whose top is at height top is behind a crest.
 * No division: side / ahead and rise / ahead are compared multiplied out
 * (ahead > 0). */
static int crest_hides(const vrx_view *view, fx32 x, fx32 top, fx32 z)
{
    fx32 dx, dz, ahead, side, rise;
    int i;

    if (g_crest_count == 0) {
        return 0;
    }
    dx = x - view->pos[0];
    dz = z - view->pos[2];
    ahead = dot3(dx, view->sin_yaw, dz, view->cos_yaw, 0, 0);
    if (ahead < g_crest_nearest + VRX_ONE) {
        return 0; /* nearer than every crest */
    }
    side = dot3(dx, view->cos_yaw, dz, -view->sin_yaw, 0, 0);
    rise = top - view->pos[1] + fx32_mul(CREST_SLACK, ahead);
    for (i = 0; i < g_crest_count; i++) {
        const crest *c = &g_crests[i];

        if (c->ahead + VRX_ONE < ahead && side >= fx32_mul(c->lo, ahead) &&
            side <= fx32_mul(c->hi, ahead) &&
            rise < fx32_mul(c->slope, ahead)) {
            return 1;
        }
    }
    return 0;
}

/* The opponents in the picture, and how far away they are. */
static void opponents_find(const vrx_view *view, int near_segment)
{
    int i;

    crests_find(view, near_segment);
    for (i = 0; i < g_opp_count; i++) {
        const fx32 *p = g_opp_scene[i].car_position;

        g_opp_shows[i] =
            depth_of(view, p[0], p[2], 3 * VRX_ONE, &g_opp_depth[i]) &&
            !crest_hides(view, p[0], p[1] + CAR_ROOF, p[2]);
    }
}

/* ---- Cars apart ------------------------------------------------------- */

void vrx_cars_apart_begin(vrx_cars_apart *apart, const vrx_view *view,
                          int near_segment)
{
    const vrx_scenery *scn = vrx_scenery_get();

    apart->gaps = 0;
    g_apart = apart;
    if (scn != NULL && scn->post_count != 0) {
        opponents_find(view, near_segment);
    } else {
        memset(g_opp_shows, 1, sizeof g_opp_shows); /* nothing to sort */
    }
}

void vrx_cars_apart_draw(vrx_cars_apart *apart, const vrx_view *view,
                         const vrx_render_scene *scene,
                         const vrx_car_spin *spin)
{
    int k;

    apart->first[0] = apart->list.count;
    car_look(&apart->list, view, scene, spin, 0);
    for (k = 0; k < VRX_SCENE_MAX_OPPONENTS; k++) {
        apart->first[k + 1] = apart->list.count;
        if (k < g_opp_count && g_opp_shows[k]) {
            car_look(&apart->list, view, &g_opp_scene[k], &g_opp_spin[k],
                     k + 1);
        }
    }
    apart->first[VRX_CARS_APART_MAX] = apart->list.count;
}

/* ---- Raised road ------------------------------------------------------ */

/* The cars on it, far to near; car -1 is the player's. */
typedef struct raised_cars {
    int count;
    struct {
        int car, block;
        fx32 depth;
    } at[VRX_SCENE_MAX_OPPONENTS + 1];
} raised_cars;

static void raised_car_add(raised_cars *cars, int car, int block, fx32 depth)
{
    int i = cars->count++;

    for (; i > 0 && cars->at[i - 1].depth < depth; i--) {
        cars->at[i] = cars->at[i - 1];
    }
    cars->at[i].car = car;
    cars->at[i].block = block;
    cars->at[i].depth = depth;
}

typedef struct raised_draw {
    vrx_quad_list *list;
    const vrx_view *view;
    const vrx_render_scene *scene;
    const vrx_car_spin *spin;
    const vrx_scenery *scn;
    const raised_view *rv;
    const raised_cars *cars;
    uint8_t seen[VRX_RAISED_MAX_BLOCKS]; /* not certainly out of view */
} raised_draw;

static int raised_post(const raised_draw *d, int k)
{
    int i = d->rv->r->first_post + k;

    return i < d->scn->post_count ? i : i - d->scn->post_count;
}

/* Project the posts of every block that can be in view, and both ends: the
 * barriers before and after share them. */
static void raised_posts(raised_draw *d)
{
    static uint8_t outside[VRX_RAISED_MAX_BLOCKS + 1];
    const vrx_raised *r = d->rv->r;
    post_setup setup;
    int k, side;

    posts_setup(d->view, &setup, r);
    for (k = 0; k <= r->count; k++) {
        int i = raised_post(d, k * VRX_RAISED_POSTS), out = ~0;

        for (side = 0; side < 2; side++) {
            out &= post_turn(d->view, &setup, &d->scn->post[side][i],
                             &g_posts[side][i]);
        }
        outside[k] = (uint8_t)out;
    }
    for (k = 0; k <= r->count; k++) {
        int i = raised_post(d, k * VRX_RAISED_POSTS);
        int here = k < r->count && (outside[k] & outside[k + 1]) == 0;

        for (side = 0; side < 2; side++) {
            if (here || k == 0 || k == r->count || d->seen[k - 1]) {
                post_finish(d->view, &setup, d->scn, side, i);
            }
            if (here) {
                int j = raised_post(d, k * VRX_RAISED_POSTS + 1);

                (void)post_turn(d->view, &setup, &d->scn->post[side][j],
                                &g_posts[side][j]);
                post_finish(d->view, &setup, d->scn, side, j);
            }
        }
        if (k < r->count) {
            d->seen[k] = (uint8_t)here;
        }
    }
}

static void raised_rail(const raised_draw *d, int k, int side)
{
    const uint8_t *ok = d->scn->post_ok[side];
    int a = raised_post(d, k * VRX_RAISED_POSTS);
    int b = raised_post(d, k * VRX_RAISED_POSTS + 1);
    int c = raised_post(d, k * VRX_RAISED_POSTS + 2);

    if (ok[a] && ok[b] && ok[c]) {
        draw_panel(d->list, d->scn, side, a, 2);
    } else if (ok[b]) {
        if (ok[a]) {
            draw_panel(d->list, d->scn, side, a, 1);
        }
        if (ok[c]) {
            draw_panel(d->list, d->scn, side, b, 1);
        }
    }
}

/* The road and the grass beside it, as wide as the barriers. */
static void raised_deck(const raised_draw *d, int k)
{
    int a = raised_post(d, k * VRX_RAISED_POSTS);
    int b = raised_post(d, k * VRX_RAISED_POSTS + 2);

    const vrx_view_vertex *const barrier[2][2] = {
        { &g_posts[0][a].foot, &g_posts[0][b].foot },
        { &g_posts[1][a].foot, &g_posts[1][b].foot }
    };

    vrx_night_reach_all(d->list);
    vrx_road_quads_block(d->list, d->view, a * 2, barrier);
}

static void raised_block_cars(const raised_draw *d, int k)
{
    int i;

    for (i = 0; i < d->cars->count; i++) {
        if (d->cars->at[i].block != k) {
            continue;
        }
        if (d->cars->at[i].car < 0) {
            draw_player(d->list, d->view, d->scene, d->spin);
        } else {
            draw_opponent(d->list, d->view, d->cars->at[i].car);
        }
    }
}

/* Earth from post `from` to post `to`, or only halfway to it. */
static void raised_bank(const raised_draw *d, int from, int to, int side,
                        int half)
{
    int a = raised_post(d, from), b = raised_post(d, to);
    const vrx_scenery_point *pa = &d->scn->post[side][a];
    const vrx_scenery_point *pb = &d->scn->post[side][b];
    const vrx_view_vertex *ta = &g_posts[side][a].foot;
    const vrx_view_vertex *tb = &g_posts[side][b].foot;
    vrx_view_vertex va, vb, middle;
    fx32 x = pb->x, z = pb->z;

    if (half) {
        x = (pa->x >> 1) + (pb->x >> 1);
        z = (pa->z >> 1) + (pb->z >> 1);
        middle.x = (ta->x >> 1) + (tb->x >> 1);
        middle.y = (ta->y >> 1) + (tb->y >> 1);
        middle.z = (ta->z >> 1) + (tb->z >> 1);
        vrx_view_project(&middle);
        tb = &middle;
    }
    vrx_view_point(d->view, pa->x, 0, pa->z, &va);
    vrx_view_point(d->view, x, 0, z, &vb);
    if (vrx_night_on) {
        vrx_night_reach_quad(d->list, ta, tb, &vb, &va, 0);
    }
    vrx_quad_add(d->list, ta, tb, &vb, &va, VRX_COLOR_EARTH);
}

/* Earth under one side of block k; nothing where it is a bridge. */
static void raised_earth(const raised_draw *d, int k, int side)
{
    int p = k * VRX_RAISED_POSTS, i;
    const uint8_t *open = &d->rv->r->open[side][p];
    const uint8_t *half = &d->rv->r->open_half[side][p];

    if (!open[0] && !open[1] && !open[2]) {
        raised_bank(d, p, p + 2, side, 0);
        return;
    }
    for (i = 0; i < 2; i++) {
        if (!open[i] && !open[i + 1]) {
            raised_bank(d, p + i, p + i + 1, side, 0);
        } else if (!half[i] && !open[i]) {
            raised_bank(d, p + i, p + i + 1, side, 1);
        } else if (!half[i] && !open[i + 1]) {
            raised_bank(d, p + i + 1, p + i, side, 1);
        }
    }
}

/* The side of block k towards the camera, with the barrier on top. */
static void raised_near_side(const raised_draw *d, int k)
{
    if (d->seen[k]) {
        raised_earth(d, k, d->rv->near_side);
        raised_rail(d, k, d->rv->near_side);
    }
}

#define FAR_EARTH 2 /* blocks either side of the bridge */

/* Block k without the side towards the camera. Seen from above, what stands
 * on the road comes after it; from below, the road hides it. */
static void raised_block(const raised_draw *d, int k)
{
    const raised_view *rv = d->rv;
    int above = d->view->pos[1] > block_height(rv->r, k, rv->along);
    int by_bridge = k >= rv->r->open_first - FAR_EARTH &&
                    k <= rv->r->open_last + FAR_EARTH;
    int side;

    if (!above && rv->near_side >= 0 && !by_bridge) {
        /* The near bank and barrier hide the road and the far barrier. */
        raised_block_cars(d, k);
        return;
    }
    if (rv->near_side >= 0 && d->seen[k] && by_bridge) {
        /* The far side shows through the gaps beside the tunnel walls. */
        raised_earth(d, k, !rv->near_side);
    }
    if (above && d->seen[k]) {
        raised_deck(d, k);
    }
    if (!rv->under) {
        for (side = 0; side < 2 && d->seen[k]; side++) {
            if (side != rv->near_side) {
                raised_rail(d, k, side);
            }
        }
        raised_block_cars(d, k);
    }
    if (!above && d->seen[k]) {
        raised_deck(d, k);
    }
}

/* Every block, towards the camera from both ends. Returns how many of them
 * come before the things under the bridge when those are drawn after the
 * road over them: up to the nearest block of the bridge. A ramp nearer than
 * that hides them. */
static int raised_order(const raised_view *rv,
                        uint8_t order[VRX_RAISED_MAX_BLOCKS])
{
    const vrx_raised *r = rv->r;
    int n = r->count, k, m = 0;
    int camera = rv->sides & VRX_RAISED_BEFORE ? 0
                 : rv->sides & VRX_RAISED_PAST
                     ? n : vrx_raised_block(r, rv->along);

    for (k = 0; k < camera; k++) {
        order[m++] = (uint8_t)k;
    }
    for (k = n - 1; k >= camera; k--) {
        order[m++] = (uint8_t)k;
    }
    if (camera > r->open_last && r->open_last >= 0) {
        return r->open_last + 1;
    }
    return camera < r->open_first && r->open_first < n
               ? camera + n - r->open_first : n;
}

/* What draw_group needs. */
typedef struct world_draw {
    vrx_quad_list *list;
    const vrx_view *view;
    const vrx_render_scene *scene;
    const vrx_car_spin *spin;
    const vrx_scenery *scn;
    const vrx_frame *gantry;
    fx32 gantry_length;
} world_draw;

/* One group, far to near, with the player's car if it is in it. */
static void draw_group(const world_draw *w, int group)
{
    draw_bucket_list(w->list, w->view, w->scn, w->gantry, w->gantry_length,
                     group, 0);
    if (group == g_car_group) {
        draw_player(w->list, w->view, w->scene, w->spin);
        draw_bucket_list(w->list, w->view, w->scn, w->gantry,
                         w->gantry_length, group, 1);
    }
}

void vrx_object_quads_add(vrx_quad_list *list, const vrx_view *view,
                          const vrx_render_scene *scene,
                          const vrx_car_spin *spin, int near_segment)
{
    const vrx_scenery *scn = vrx_scenery_get();
    const vrx_track *trk = vrx_track_get();
    static raised_draw raised;
    world_draw world;
    raised_cars cars;
    raised_view rv;
    vrx_frame gantry;
    fx32 car_depth, depth, gantry_length = 0;
    uint8_t order[VRX_RAISED_MAX_BLOCKS];
    int i, prof, group, block, after, under_first, under_at;

    if (scn == NULL || trk == NULL || scn->post_count == 0) {
        for (i = 0; i < g_opp_count; i++) {
            draw_opponent(list, view, i);
        }
        draw_player(list, view, scene, spin);
        g_apart = NULL;
        return;
    }
    prof = vrx_prof_enter(VRX_PROF_SCENERY);
    vrx_night_reach_all(list);
    if (g_apart == NULL) {
        opponents_find(view, near_segment);
    }
    raised_set(&rv, view);
    /* -1 = empty; without a raised road there is one group. */
    memset(g_bucket, 0xFF, rv.r != NULL ? sizeof g_bucket : sizeof g_bucket[0]);
    memset(g_bucket_top, 0, sizeof g_bucket_top);
    g_item_count = 0;
    cars.count = 0;
    depth_of(view, scene->car_position[0], scene->car_position[2], 0,
             &car_depth);
    block = car_block(&rv, scene->car_position, &g_car_group);
    if (block >= 0) {
        g_car_group = -1;
        raised_car_add(&cars, -1, block, car_depth);
    }

    find_props(scn, view, scene, car_depth, &rv);
    vrx_prof_enter(VRX_PROF_POSTS);
    if (rv.r != NULL) {
        raised.list = list;
        raised.view = view;
        raised.scene = scene;
        raised.spin = spin;
        raised.scn = scn;
        raised.rv = &rv;
        raised.cars = &cars;
    }
    collect_barrier(scn, view, scene, car_depth, &rv,
                    near_segment /
                        (trk->header.segment_count / scn->post_count));
    vrx_prof_enter(VRX_PROF_SCENERY);
    for (i = 0; i < scn->tree_count; i++) {
        if (depth_of(view, scn->tree[i].x, scn->tree[i].z, 2 * VRX_ONE,
                     &depth) && !vrx_night_hides(depth)) {
            group = rv.r != NULL ? group_of(&rv, rv.r->tree[i]) : GROUP_BEHIND;
            after = depth < car_depth;
            depth = behind_props(scn->tree[i].x, scn->tree[i].z, depth, &after);
            add_item(group, after, depth, ITEM_TREE, 0, i, 0);
        }
    }
    for (i = 0; i < g_opp_count; i++) {
        if (g_opp_shows[i]) {
            depth = g_opp_depth[i];
            block = car_block(&rv, g_opp_scene[i].car_position, &group);
            if (block >= 0) {
                raised_car_add(&cars, i, block, depth);
            } else {
                after = depth < car_depth;
                depth = behind_props(g_opp_scene[i].car_position[0],
                                     g_opp_scene[i].car_position[2], depth,
                                     &after);
                add_item(group, after, depth, ITEM_CAR, 0, i, 0);
            }
        }
    }
    /* The last to come into the furthest bucket are drawn first: the
     * mountains behind everything. */
    for (i = 0; i < g_seen_count; i++) {
        add_item(g_seen[i].group, g_seen[i].after, g_seen[i].far_depth,
                 ITEM_PROP, 0, g_seen[i].index, 0);
    }
    if (scn->has_gantry && gantry_frame(scn, view, &gantry, &gantry_length)) {
        for (i = 0; i < GANTRY_PARTS; i++) {
            vrx_view_vertex mid;
            box b;

            gantry_box(i, gantry_length, &b);
            vrx_frame_point(&gantry, (b.x0 + b.x1) / 2, 0, 0, &mid);
            if (mid.z > -7 * VRX_ONE) {
                /* Both legs stand clear of every road. */
                (void)car_block(&rv, (const fx32[3]){ scn->gantry[0].x, 0,
                                                      scn->gantry[0].z },
                                &group);
                add_item(group, mid.z < car_depth, mid.z, ITEM_GANTRY, 0, i,
                         0);
            }
        }
    }

    if (!view->far) { /* from high up a lamp is less than a pixel */
        const vrx_night_lamp *lamps;
        int n = vrx_night_lamps(&lamps);

        for (i = 0; i < n; i++) {
            if (depth_of(view, lamps[i].foot[0], lamps[i].foot[2],
                         3 * VRX_ONE, &depth)) {
                (void)car_block(&rv, lamps[i].foot, &group);
                after = depth < car_depth;
                depth = behind_props(lamps[i].foot[0], lamps[i].foot[2], depth,
                                     &after);
                add_item(group, after, depth, ITEM_LAMP, 0, i, 0);
            }
        }
    }

    world.list = list;
    world.view = view;
    world.scene = scene;
    world.spin = spin;
    world.scn = scn;
    world.gantry = &gantry;
    world.gantry_length = gantry_length;
    if (rv.r == NULL) {
        draw_group(&world, GROUP_BEHIND);
        g_apart = NULL;
        vrx_prof_leave(prof);
        return;
    }
    /* Under the bridge comes before the road over it when that is seen from
     * above, after it when it is the ceiling. */
    under_first = !rv.under &&
                  (rv.near_side < 0 || view->pos[1] > rv.r->highest);
    under_at = raised_order(&rv, order);
    raised_posts(&raised);
    draw_group(&world, GROUP_BEHIND);
    if (under_first) {
        draw_group(&world, GROUP_UNDER);
    }
    for (i = 0; i < rv.r->count; i++) {
        raised_block(&raised, order[i]);
        if (i + 1 == under_at && !under_first) {
            draw_group(&world, GROUP_UNDER);
        }
    }
    for (i = 0; i < rv.r->count && rv.near_side >= 0; i++) {
        raised_near_side(&raised, order[i]);
    }
    draw_group(&world, GROUP_FRONT);
    g_apart = NULL;
    vrx_prof_leave(prof);
}
