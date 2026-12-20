/* Cars and scenery as quads (S4-6). See vrx_object_quads.h. */

#include "graphics/vrx_object_quads.h"

#include <stddef.h>
#include <string.h>

#include "math/fx_mat3.h"
#include "math/fx_trig.h"
#include "physics/vrx_physics.h"
#include "world/vrx_scenery.h"
#include "world/vrx_track.h"

#define CM(x) ((fx32)((x) * 65536 / 100)) /* whole centimetres */

/* ---- Local frames ---------------------------------------------------- */

/* A box or car frame seen from the camera: local point p appears in view
 * space at origin + p.x * axis[0] + p.y * axis[1] + p.z * axis[2]. */
typedef struct frame {
    fx32 origin[3];
    fx32 axis[3][3];
    fx_vec3 eye; /* the camera in local coordinates */
} frame;

static inline fx32 dot3(fx32 a, fx32 b, fx32 c, fx32 d, fx32 e, fx32 f)
{
    return (fx32)(((int64_t)a * b + (int64_t)c * d + (int64_t)e * f) >> 16);
}

/* R: local -> world rotation, columns = local axes. */
static void frame_set(frame *f, const vrx_view *v, const fx_mat3 *R,
                      const fx32 position[3])
{
    fx32 d[3];
    int i;

    for (i = 0; i < 3; i++) {
        d[i] = position[i] - v->pos[i];
    }
    for (i = 0; i < 4; i++) {
        fx32 x = i < 3 ? R->m[0][i] : d[0];
        fx32 y = i < 3 ? R->m[1][i] : d[1];
        fx32 z = i < 3 ? R->m[2][i] : d[2];
        fx32 *out = i < 3 ? f->axis[i] : f->origin;
        fx32 ahead = dot3(x, v->sin_yaw, z, v->cos_yaw, 0, 0);

        out[0] = dot3(x, v->cos_yaw, z, -v->sin_yaw, 0, 0);
        out[1] = dot3(y, v->cos_pitch, ahead, -v->sin_pitch, 0, 0);
        out[2] = dot3(y, v->sin_pitch, ahead, v->cos_pitch, 0, 0);
    }
    f->eye.x = -dot3(d[0], R->m[0][0], d[1], R->m[1][0], d[2], R->m[2][0]);
    f->eye.y = -dot3(d[0], R->m[0][1], d[1], R->m[1][1], d[2], R->m[2][1]);
    f->eye.z = -dot3(d[0], R->m[0][2], d[1], R->m[1][2], d[2], R->m[2][2]);
}

static void frame_point(const frame *f, fx32 x, fx32 y, fx32 z,
                        vrx_view_vertex *out)
{
    out->x = f->origin[0] +
             dot3(x, f->axis[0][0], y, f->axis[1][0], z, f->axis[2][0]);
    out->y = f->origin[1] +
             dot3(x, f->axis[0][1], y, f->axis[1][1], z, f->axis[2][1]);
    out->z = f->origin[2] +
             dot3(x, f->axis[0][2], y, f->axis[1][2], z, f->axis[2][2]);
    vrx_view_project(out);
}

typedef struct box {
    fx32 x0, x1, y0, y1, z0, z1;
} box;

/* The faces of a box that face the camera. They never overlap each other. */
static void add_box(vrx_quad_list *list, const frame *f, const box *b,
                    vrx_color color)
{
    vrx_view_vertex v[8];
    int i;

    for (i = 0; i < 8; i++) {
        frame_point(f, i & 1 ? b->x1 : b->x0, i & 2 ? b->y1 : b->y0,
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

/* ---- Car (shape: vrx_render.c, D-S3-26..28) -------------------------- */

#define BODY_HALF_WIDTH CM(65)
#define NOSE_START      CM(190)
#define WHEEL_R         CM(30)
#define WHEEL_HALF      CM(10)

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
         * units, here times 256. */
        int64_t step = ((int64_t)scene->wheel_speed[w] * 148343) >> 8;
        spin->phase[w] += (uint32_t)step * ticks;
    }
}

/* Hexagonal prism, axle along x, steered about y. */
static void add_wheel(vrx_quad_list *list, const frame *f,
                      const vrx_render_scene *scene,
                      const vrx_car_spin *spin, int w)
{
    vrx_view_vertex v[2][6];
    fx32 ry[6], rz[6];
    fx_turn steer = w < 2 ? (fx_turn)scene->car_steer : 0;
    fx32 cs = fx_cos(steer), sn = fx_sin(steer);
    fx32 length = scene->wheel_suspension[w];
    fx32 ex, ey, ez, cy;
    fx_vec3 mount;
    int k, s;

    vrx_phys_wheel_mount_body(w, &mount);
    length = length < VRX_PHYS_SUS_MIN   ? VRX_PHYS_SUS_MIN
             : length > VRX_PHYS_SUS_MAX ? VRX_PHYS_SUS_MAX
                                         : length;
    cy = mount.y - (length - WHEEL_R);

    /* The camera from the wheel: which faces can it see? */
    ex = dot3(f->eye.x - mount.x, cs, f->eye.z - mount.z, -sn, 0, 0);
    ez = dot3(f->eye.x - mount.x, sn, f->eye.z - mount.z, cs, 0, 0);
    ey = f->eye.y - cy;

    for (k = 0; k < 3; k++) {
        fx_turn a = (fx_turn)((spin->phase[w] >> 16) + (unsigned)k * 10923u);

        ry[k] = fx32_mul(fx_cos(a), WHEEL_R);
        rz[k] = fx32_mul(fx_sin(a), WHEEL_R);
        ry[k + 3] = -ry[k];
        rz[k + 3] = -rz[k];
    }
    for (s = 0; s < 2; s++) {
        fx32 lx = s ? WHEEL_HALF : -WHEEL_HALF;

        for (k = 0; k < 6; k++) {
            frame_point(f, mount.x + dot3(lx, cs, rz[k], sn, 0, 0),
                        cy + ry[k],
                        mount.z + dot3(rz[k], cs, lx, -sn, 0, 0), &v[s][k]);
        }
    }
    for (k = 0; k < 6; k++) {
        int n = k < 5 ? k + 1 : 0;
        /* m = middle of the side; visible when eye . m > m . m, and
         * |m| = R cos 30 degrees. Both doubled here. */
        fx32 d = dot3(ey, ry[k] + ry[n], ez, rz[k] + rz[n], 0, 0);

        if (d > CM(9) * 3 / 2) {
            vrx_quad_add(list, &v[0][k], &v[0][n], &v[1][n], &v[1][k],
                         VRX_COLOR_TYRE);
        }
    }
    if (ex > WHEEL_HALF || ex < -WHEEL_HALF) {
        const vrx_view_vertex *c = v[ex > 0];

        vrx_quad_add(list, &c[0], &c[1], &c[2], &c[3], VRX_COLOR_TYRE);
        vrx_quad_add(list, &c[0], &c[3], &c[4], &c[5], VRX_COLOR_TYRE);
    }
}

void vrx_car_quads_add(vrx_quad_list *list, const vrx_view *view,
                       const vrx_render_scene *scene,
                       const vrx_car_spin *spin)
{
    vrx_car_quads_add_color(list, view, scene, spin, VRX_COLOR_CAR);
}

void vrx_car_quads_add_color(vrx_quad_list *list, const vrx_view *view,
                             const vrx_render_scene *scene,
                             const vrx_car_spin *spin, vrx_color color)
{
    static const box body = { -BODY_HALF_WIDTH, BODY_HALF_WIDTH, -CM(20),
                              CM(55), -NOSE_START, NOSE_START };
    static const box nose = { -CM(35), CM(35), CM(55), CM(85), NOSE_START,
                              CM(260) };
    fx_mat3 R = fx_mat3_from_euler(scene->car_yaw, scene->car_pitch,
                                   scene->car_roll);
    frame f;
    int first, side, i;

    frame_set(&f, view, &R, scene->car_position);
    if (f.origin[2] < -4 * VRX_ONE) {
        return; /* behind the camera */
    }

    /* The parts are convex and flat planes separate them (nose: z = 1.9;
     * wheels: the body sides; front and rear: z = 0), so the side of each
     * plane the camera is on gives the order. */
    if (f.eye.z < NOSE_START) {
        add_box(list, &f, &nose, color);
    }
    first = f.eye.z > 0 ? 2 : 0; /* rear wheels first when seen from ahead */
    for (side = 0; side < 2; side++) { /* wheels beyond the body */
        fx32 out = side ? f.eye.x : -f.eye.x;

        for (i = 0; i < 2 && out <= BODY_HALF_WIDTH; i++) {
            add_wheel(list, &f, scene, spin, (first ^ (i * 2)) + side);
        }
    }
    add_box(list, &f, &body, color);
    for (side = 0; side < 2; side++) { /* wheels on the camera's side */
        fx32 out = side ? f.eye.x : -f.eye.x;

        for (i = 0; i < 2 && out > BODY_HALF_WIDTH; i++) {
            add_wheel(list, &f, scene, spin, (first ^ (i * 2)) + side);
        }
    }
    if (f.eye.z >= NOSE_START) {
        add_box(list, &f, &nose, color);
    }
}

/* ---- Depth sorting --------------------------------------------------- */

enum { ITEM_PANEL, ITEM_TREE, ITEM_GANTRY, ITEM_CAR };

typedef struct item {
    int16_t next;
    uint8_t type, length; /* length: posts to the panel's far end */
    uint8_t side;
    uint16_t index;
} item;

#define MAX_ITEMS \
    (2 * VRX_SCENERY_MAX_POSTS + VRX_SCENERY_MAX_TREES + 8 + \
     VRX_SCENE_MAX_OPPONENTS)
#define BUCKETS   256 /* 1 m of depth each; the rest shares the last one */

typedef struct post_view {
    vrx_view_vertex foot, top;
} post_view;

static item g_items[MAX_ITEMS];
static int g_item_count;
/* [0] is drawn before the car, [1] after it. */
static int16_t g_bucket[2][BUCKETS];
static post_view g_posts[2][VRX_SCENERY_MAX_POSTS];

static const vrx_render_scene *g_opp_scene;
static const vrx_car_spin *g_opp_spin;
static int g_opp_count;

void vrx_object_quads_set_opponents(const vrx_render_scene *cars,
                                    const vrx_car_spin *spins, int count)
{
    g_opp_scene = cars;
    g_opp_spin = spins;
    g_opp_count = cars == NULL || spins == NULL || count < 0 ? 0
                  : count > VRX_SCENE_MAX_OPPONENTS ? VRX_SCENE_MAX_OPPONENTS
                                                    : count;
}

static void draw_opponent(vrx_quad_list *list, const vrx_view *view, int k)
{
    vrx_car_quads_add_color(list, view, &g_opp_scene[k], &g_opp_spin[k],
                            (vrx_color)(VRX_COLOR_OPPONENT + k));
}

static void add_item(int after_car, fx32 depth, int type, int side, int index,
                     int length)
{
    int slot = depth < 0 ? 0 : depth >> 16;
    item *it = &g_items[g_item_count];

    slot = slot < BUCKETS ? slot : BUCKETS - 1;
    it->type = (uint8_t)type;
    it->side = (uint8_t)side;
    it->length = (uint8_t)length;
    it->index = (uint16_t)index;
    it->next = g_bucket[after_car][slot];
    g_bucket[after_car][slot] = (int16_t)g_item_count++;
}

/* ---- Scenery (shapes: vrx_render.c, D-S3-47) ------------------------- */

#define PANEL_HEIGHT CM(80)
#define GANTRY_PARTS 5 /* two legs, three pieces of beam */
#define SINGLE_POSTS 12 /* drawn one by one this far from the car */

static void post_at(const vrx_view *view, const vrx_scenery_point *p,
                    post_view *out)
{
    vrx_view_point(view, p->x, 0, p->z, &out->foot);
    out->top.x = out->foot.x;
    out->top.y = out->foot.y + fx32_mul(PANEL_HEIGHT, view->cos_pitch);
    out->top.z = out->foot.z + fx32_mul(PANEL_HEIGHT, view->sin_pitch);
    vrx_view_project(&out->top);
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
                          int side, int i, int length)
{
    int n = scn->post_count;
    int j = i + length < n ? i + length : i + length - n;
    const post_view *a = &g_posts[side][i], *b = &g_posts[side][j];
    fx32 za = a->foot.z, zb = b->foot.z;
    fx32 depth = (za >> 1) + (zb >> 1);
    int after = depth < car_depth;

    if (a->foot.code & a->top.code & b->foot.code & b->top.code) {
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
    add_item(after, depth, ITEM_PANEL, side, i, length);
}

static void collect_barrier(const vrx_scenery *scn, const vrx_view *view,
                            const vrx_render_scene *scene, fx32 car_depth,
                            int near_post)
{
    int n = scn->post_count;
    int side, i, d;

    for (side = 0; side < 2; side++) {
        const uint8_t *ok = scn->post_ok[side];

        for (i = 0; i < n; i += 2) {
            post_at(view, &scn->post[side][i], &g_posts[side][i]);
        }
        /* Panels change colour every two, so a pair can be one quad. Near
         * the car they stay single, to keep the bends round. */
        for (i = 0; i + 1 < n; i += 2) {
            int end = i + 2 < n ? i + 2 : 0;

            d = i > near_post ? i - near_post : near_post - i;
            d = d > n / 2 ? n - d : d;
            if (d > SINGLE_POSTS && ok[i] && ok[i + 1] && ok[end]) {
                collect_panel(scn, view, scene, car_depth, side, i, 2);
                continue;
            }
            if (!ok[i + 1]) {
                continue; /* both panels touch it */
            }
            post_at(view, &scn->post[side][i + 1], &g_posts[side][i + 1]);
            if (ok[i]) {
                collect_panel(scn, view, scene, car_depth, side, i, 1);
            }
            if (ok[end]) {
                collect_panel(scn, view, scene, car_depth, side, i + 1, 1);
            }
        }
    }
}

static void draw_panel(vrx_quad_list *list, const vrx_scenery *scn,
                       const item *it)
{
    int n = scn->post_count;
    int j = it->index + it->length;
    const post_view *a = &g_posts[it->side][it->index];
    const post_view *b = &g_posts[it->side][j < n ? j : j - n];

    vrx_quad_add(list, &a->foot, &b->foot, &b->top, &a->top,
                 (it->index >> 1) & 1 ? VRX_COLOR_BARRIER_WHITE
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
    fx32 h = t->height;
    fx32 low = h * 3 / 10, high = h - low;
    vrx_view_vertex v[4], apex, trunk[4];
    int k;

    vrx_view_point(view, t->x, 0, t->z, &trunk[0]);
    vrx_view_point(view, t->x, h * 2 / 5, t->z, &trunk[3]);
    trunk[1] = trunk[0];
    trunk[2] = trunk[3];
    trunk[0].x -= CM(15);
    trunk[3].x -= CM(15);
    trunk[1].x += CM(15);
    trunk[2].x += CM(15);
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
                         k & 1 ? VRX_COLOR_LEAF_DARK : VRX_COLOR_LEAF);
        }
    }
}

/* The gantry's own frame: x from the left leg to the right one. */
static int gantry_frame(const vrx_scenery *scn, const vrx_view *view,
                        frame *f, fx32 *length)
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
    frame_set(f, view, &R, origin);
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

static void draw_bucket_list(vrx_quad_list *list, const vrx_view *view,
                             const vrx_scenery *scn, const frame *gantry,
                             fx32 gantry_length, int after_car)
{
    int slot, i;

    for (slot = BUCKETS - 1; slot >= 0; slot--) {
        for (i = g_bucket[after_car][slot]; i >= 0; i = g_items[i].next) {
            const item *it = &g_items[i];
            box b;

            switch (it->type) {
            case ITEM_PANEL:
                draw_panel(list, scn, it);
                break;
            case ITEM_TREE:
                draw_tree(list, view, &scn->tree[it->index]);
                break;
            case ITEM_CAR:
                draw_opponent(list, view, it->index);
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
    side = side < 0 ? -side : side;
    /* 90 degree view: side <= depth, with the camera pitched a little. */
    return ahead > -reach && side - reach * 2 < ahead + (ahead >> 4);
}

void vrx_object_quads_add(vrx_quad_list *list, const vrx_view *view,
                          const vrx_render_scene *scene,
                          const vrx_car_spin *spin, int near_segment)
{
    const vrx_scenery *scn = vrx_scenery_get();
    const vrx_track *trk = vrx_track_get();
    frame gantry;
    fx32 car_depth, depth, gantry_length = 0;
    int i;

    if (scn == NULL || trk == NULL || scn->post_count == 0) {
        for (i = 0; i < g_opp_count; i++) {
            draw_opponent(list, view, i);
        }
        vrx_car_quads_add(list, view, scene, spin);
        return;
    }
    memset(g_bucket, 0xFF, sizeof g_bucket); /* -1 = empty */
    g_item_count = 0;
    depth_of(view, scene->car_position[0], scene->car_position[2], 0,
             &car_depth);

    collect_barrier(scn, view, scene, car_depth,
                    near_segment /
                        (trk->header.segment_count / scn->post_count));
    for (i = 0; i < scn->tree_count; i++) {
        if (depth_of(view, scn->tree[i].x, scn->tree[i].z, 2 * VRX_ONE,
                     &depth)) {
            add_item(depth < car_depth, depth, ITEM_TREE, 0, i, 0);
        }
    }
    for (i = 0; i < g_opp_count; i++) {
        const fx32 *p = g_opp_scene[i].car_position;

        if (depth_of(view, p[0], p[2], 3 * VRX_ONE, &depth)) {
            add_item(depth < car_depth, depth, ITEM_CAR, 0, i, 0);
        }
    }
    if (scn->has_gantry && gantry_frame(scn, view, &gantry, &gantry_length)) {
        for (i = 0; i < GANTRY_PARTS; i++) {
            vrx_view_vertex mid;
            box b;

            gantry_box(i, gantry_length, &b);
            frame_point(&gantry, (b.x0 + b.x1) / 2, 0, 0, &mid);
            if (mid.z > -7 * VRX_ONE) {
                add_item(mid.z < car_depth, mid.z, ITEM_GANTRY, 0, i, 0);
            }
        }
    }

    draw_bucket_list(list, view, scn, &gantry, gantry_length, 0);
    vrx_car_quads_add(list, view, scene, spin);
    draw_bucket_list(list, view, scn, &gantry, gantry_length, 1);
}
