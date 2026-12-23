/* The cameras of the replay (D-CRR-13). See vrx_tv_camera.h. */

#include "graphics/vrx_tv_camera.h"

#include <string.h>

#include "math/fx_vec3.h"
#include "world/vrx_track.h"

#define M(x) ((fx32)((x) * 65536))

#define STRETCH_M    110      /* of road for each camera, about */
#define MIN_SHOTS    VRX_TV_KINDS
#define MIN_SEEN     4        /* samples, or the camera before stays on */
#define TREE_CLEAR   M(3)     /* from a trunk: twice the crown */
#define CAR_HEIGHT   M(0.8)
#define LINE_CLEAR   M(0.3)   /* road this much below the line of sight */
#define TREE_WIDTH   M(1.6)
#define RAIL_TOP     M(0.9)   /* barrier over the ground */
#define RAIL_WIDTH   M(1.5)   /* half of a panel, a little more */
#define PROP_CLEAR   M(1.5)   /* above a stand or rock */
#define HOLD_TICKS   60u      /* a camera stays on at least this long */

/* Height over the ground, distance beyond the barrier; the zoom is the
 * distance to the car over zoom_at, between the limits. */
typedef struct tv_kind {
    fx32 height, beyond, zoom_at, zoom_min, zoom_max;
} tv_kind;

static const tv_kind g_kind[VRX_TV_KINDS] = {
    { M(3), M(2), M(1), M(1.6), M(1.6) },
    { M(5), M(2.5), M(8), M(1.5), M(6) },
    { M(1.7), M(1), M(1), M(2), M(2) },
    { M(14), M(2.5), M(16), M(1.2), M(3) }
};

static fx32 flat_distance(const fx32 a[3], const fx32 b[3])
{
    fx_vec3 d = { b[0] - a[0], VRX_ZERO, b[2] - a[2] };

    return fx_vec3_len(d);
}

/* Beside segment s, `off` to its right, at the ground there. */
static void beside(int s, fx32 off, fx32 out[3])
{
    const vrx_track_segment *seg = &vrx_track_segments()[s];
    fx_vec3 t = { seg->tangent[0], VRX_ZERO, seg->tangent[2] };
    fx_vec3 y = { VRX_ZERO, VRX_ONE, VRX_ZERO };
    fx_vec3 r = fx_vec3_cross(t, y);
    vrx_track_ground g;

    fx_vec3_normalize(&r);
    out[0] = seg->center[0] + fx32_mul(r.x, off);
    out[1] = 0;
    out[2] = seg->center[2] + fx32_mul(r.z, off);
    if (vrx_track_has_relief()) {
        out[1] = seg->center[1];
        if (vrx_track_ground_at(out, s, &g)) {
            out[1] = g.height;
        }
    }
}

/* Beyond the barrier of every road, at any height, and clear of trees and
 * the gantry. */
static int is_free(const fx32 p[3], fx32 beyond)
{
    const vrx_track_segment *segs = vrx_track_segments();
    const vrx_scenery *scn = vrx_scenery_get();
    int n = vrx_track_get()->header.segment_count, i;

    for (i = 0; i < n; i++) {
        int64_t dx = (int64_t)p[0] - segs[i].center[0];
        int64_t dz = (int64_t)p[2] - segs[i].center[2];
        int64_t lim = (int64_t)(segs[i].width >> 1) + segs[i].barrier +
                      beyond - M(0.3);

        if (dx * dx + dz * dz < lim * lim) {
            return 0;
        }
    }
    for (i = 0; scn != NULL && i < scn->tree_count; i++) {
        int64_t dx = (int64_t)p[0] - scn->tree[i].x;
        int64_t dz = (int64_t)p[2] - scn->tree[i].z;

        if (dx * dx + dz * dz < (int64_t)TREE_CLEAR * TREE_CLEAR) {
            return 0;
        }
    }
    for (i = 0; scn != NULL && scn->has_gantry && i < 2; i++) {
        int64_t dx = (int64_t)p[0] - scn->gantry[i].x;
        int64_t dz = (int64_t)p[2] - scn->gantry[i].z;

        if (dx * dx + dz * dz < (int64_t)TREE_CLEAR * TREE_CLEAR) {
            return 0;
        }
    }
    return 1;
}

/* A line of sight from above: unit direction, length, and the heights. */
typedef struct sight {
    fx32 x, z, dir_x, dir_z, length, from, to;
} sight;

/* Is something at (x, z), `half` wide with its top at `top`, in the way? */
static int in_the_way(const sight *l, fx32 x, fx32 z, fx32 half, fx32 top)
{
    int64_t dx = (int64_t)x - l->x, dz = (int64_t)z - l->z;
    fx32 along = (fx32)((dx * l->dir_x + dz * l->dir_z) >> 16);
    fx32 side = (fx32)((dx * l->dir_z - dz * l->dir_x) >> 16);

    if (along < VRX_ONE || along > l->length - 2 * VRX_ONE || side > half ||
        side < -half) {
        return 0;
    }
    return top > l->from + (fx32)((int64_t)(l->to - l->from) * along /
                                  l->length);
}

/* The barrier between the camera, beside segment `at`, and segment s. */
static int rail_hides(const sight *l, const vrx_scenery *scn, int at, int s)
{
    int n = vrx_track_get()->header.segment_count, side, k;
    int step = n / scn->post_count, d = s - at, count;

    d += d > n / 2 ? -n : d < -n / 2 ? n : 0;
    count = (d < 0 ? -d : d) / step;
    for (k = 2; k < count; k++) {
        int post = (at + (d < 0 ? -k : k) * step + n) % n / step;

        post = post < scn->post_count ? post : 0;
        for (side = 0; side < 2; side++) {
            const vrx_scenery_point *p = &scn->post[side][post];

            if (scn->post_ok[side][post] &&
                in_the_way(l, p->x, p->z, RAIL_WIDTH, p->y + RAIL_TOP)) {
                return 1;
            }
        }
    }
    return 0;
}

/* The large scenery (D-SCN-1) between the camera and `to`. A stand or rock
 * that the camera stands on does not count. */
static int prop_hides(const sight *l, const vrx_props *props,
                      const fx32 p[3], const fx32 to[3])
{
    int i;

    for (i = 0; props != NULL && i < props->count; i++) {
        const vrx_prop *q = &props->prop[i];
        int64_t dx = (int64_t)q->x - l->x, dz = (int64_t)q->z - l->z;
        fx32 along = (fx32)((dx * l->dir_x + dz * l->dir_z) >> 16);
        fx32 side = (fx32)((dx * l->dir_z - dz * l->dir_x) >> 16);

        if (side > q->reach || side < -q->reach || along < -q->reach ||
            along > l->length + q->reach) {
            continue; /* far from the line */
        }
        if (vrx_prop_blocks(q, p, to) &&
            !vrx_prop_covers(q, p[0], p[2], VRX_ZERO)) {
            return 1;
        }
    }
    return 0;
}

/* Up onto the stand or rock that a camera would stand inside. */
static void onto_props(fx32 p[3])
{
    const vrx_scenery *scn = vrx_scenery_get();
    const vrx_props *props = scn != NULL ? scn->props : NULL;
    int i;

    for (i = 0; props != NULL && i < props->count; i++) {
        const vrx_prop *q = &props->prop[i];

        if (vrx_prop_covers(q, p[0], p[2], VRX_HALF) &&
            p[1] < q->top + PROP_CLEAR) {
            p[1] = q->top + PROP_CLEAR;
        }
    }
}

/* Does a camera at p, beside segment `at`, see a car on segment s? */
static int sees(const fx32 p[3], int at, int s)
{
    const vrx_track_segment *segs = vrx_track_segments();
    const vrx_scenery *scn = vrx_scenery_get();
    int n = vrx_track_get()->header.segment_count, i;
    fx_vec3 d = { segs[s].center[0] - p[0], VRX_ZERO,
                  segs[s].center[2] - p[2] };
    sight l;

    l.length = fx_vec3_normalize(&d);
    l.x = p[0];
    l.z = p[2];
    l.dir_x = d.x;
    l.dir_z = d.z;
    l.from = p[1];
    l.to = segs[s].center[1] + CAR_HEIGHT;
    if (scn != NULL && scn->post_count > 0) {
        int post = s / (n / scn->post_count);

        post = post < scn->post_count ? post : scn->post_count - 1;
        if (scn->post_top[0][post] != 0 || scn->post_top[1][post] != 0) {
            return 0; /* in the tunnel */
        }
        {
            const fx32 car[3] = { segs[s].center[0], l.to,
                                  segs[s].center[2] };

            if (prop_hides(&l, scn->props, p, car)) {
                return 0;
            }
        }
        if (rail_hides(&l, scn, at, s)) {
            return 0;
        }
        for (i = 0; i < scn->tree_count; i++) {
            if (in_the_way(&l, scn->tree[i].x, scn->tree[i].z, TREE_WIDTH,
                           scn->tree[i].height)) {
                return 0;
            }
        }
    }
    for (i = 0; vrx_track_has_relief() && i < n; i += 2) {
        if (in_the_way(&l, segs[i].center[0], segs[i].center[2],
                       segs[i].width >> 1, segs[i].center[1] + LINE_CLEAR)) {
            return 0;
        }
    }
    return 1;
}

/* The best place for a camera of this kind on the stretch of `length`
 * segments from `from`; 0 when there is none. */
static int place_one(vrx_tv_shot *shot, int kind, int from, int length,
                     int side)
{
    const tv_kind *k = &g_kind[kind];
    const vrx_track_segment *segs = vrx_track_segments();
    int n = vrx_track_get()->header.segment_count, t, i;

    memset(shot, 0, sizeof *shot);
    shot->kind = (uint8_t)kind;
    shot->from = (int16_t)from;
    for (t = 0; t < 14 && shot->seen < VRX_TV_SAMPLES; t++) {
        /* From just past the middle outwards, this side and the other. */
        int step = (t / 2 + 1) / 2 * (t / 2 & 1 ? 1 : -1);
        int s = (from + length * 9 / 16 + step * length / 8 + n) % n;
        fx32 off = (segs[s].width >> 1) + segs[s].barrier + k->beyond;
        int right = (t & 1) != side, seen = 0;
        fx32 p[3];

        beside(s, right ? off : -off, p);
        if (!is_free(p, k->beyond)) {
            continue;
        }
        p[1] += k->height;
        onto_props(p);
        for (i = 0; i < VRX_TV_SAMPLES; i++) {
            seen += sees(p, s, (from + length * (2 * i + 1) /
                                        (2 * VRX_TV_SAMPLES)) % n);
        }
        if (seen > shot->seen) {
            shot->seen = (uint8_t)seen;
            shot->segment = (int16_t)s;
            memcpy(shot->position, p, sizeof shot->position);
        }
    }
    return shot->seen >= MIN_SEEN;
}

void vrx_tv_cameras_place(vrx_tv_cameras *tv)
{
    const vrx_track *trk = vrx_track_get();
    const vrx_track_segment *segs = vrx_track_segments();
    int64_t lap = 0;
    int n, i, want;

    memset(tv, 0, sizeof *tv);
    if (trk == NULL || segs == NULL || trk->header.segment_count < 64) {
        return;
    }
    n = trk->header.segment_count;
    for (i = 0; i < n; i++) {
        lap += flat_distance(segs[i].center, segs[(i + 1) % n].center);
    }
    want = (int)((lap >> 16) / STRETCH_M);
    want = want < MIN_SHOTS ? MIN_SHOTS
           : want > VRX_TV_MAX_SHOTS ? VRX_TV_MAX_SHOTS : want;
    for (i = 0; i < want; i++) {
        int from = n * i / want, length = n * (i + 1) / want - from;

        if (place_one(&tv->shot[tv->count], tv->count % VRX_TV_KINDS, from,
                      length, i & 1)) {
            tv->count++;
        }
    }
}

int vrx_tv_cameras_update(vrx_tv_cameras *tv, const vrx_sim_state *sim,
                          vrx_render_scene *scene)
{
    const vrx_tv_shot *shot;
    const tv_kind *k;
    fx32 zoom;
    int i, at = tv->count - 1, cut = 0;

    if (tv->count == 0) {
        return 0;
    }
    /* The last one whose stretch starts at or before the car. */
    for (i = 0; i < tv->count; i++) {
        if (tv->shot[i].from <= sim->track_hint) {
            at = i;
        }
    }
    if (!tv->started || sim->tick < tv->cut_tick ||
        (at != tv->active && sim->tick - tv->cut_tick >= HOLD_TICKS)) {
        cut = !tv->started || at != tv->active;
        tv->started = 1;
        tv->active = at;
        tv->cut_tick = sim->tick;
    }
    shot = &tv->shot[tv->active];
    k = &g_kind[shot->kind];
    zoom = fx32_div(flat_distance(shot->position, scene->car_position),
                    k->zoom_at);
    scene->camera_follow = 0;
    scene->camera_look_at = 1;
    for (i = 0; i < 3; i++) {
        scene->camera_position[i] = shot->position[i];
        scene->camera_target[i] = scene->car_position[i];
    }
    scene->camera_zoom = zoom < k->zoom_min   ? k->zoom_min
                         : zoom > k->zoom_max ? k->zoom_max
                                              : zoom;
    return cut;
}
