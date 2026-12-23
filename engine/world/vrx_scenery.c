/* Scenery placement (S3d, D-S3-47). See vrx_scenery.h. */

#include "world/vrx_scenery.h"

#include <string.h>

#include "core/vrx_slow_ram.h"
#include "math/fx_vec3.h"
#include "world/vrx_raised.h"
#include "world/vrx_track.h"

#define TREE_EVERY      7              /* segments between tree candidates */
#define POST_MIN_STEP   2              /* segments between barrier posts */
/* At least this far apart along the lap (D-SW-7): circuits with short
 * segments (the Sidewinder's are 0.46 m) would otherwise get a post every
 * metre and a tree every 3 m. Longer than every older circuit's spacing,
 * so their scenery is unchanged. */
#define POST_SPACING_M  ((fx32)(5 * 65536 / 2)) /* 2.5 m */
#define TREE_SPACING_M  ((fx32)(19 * 65536 / 2)) /* 9.5 m */
#define CLEARANCE_SLACK ((fx32)16384)  /* 0.25 m: segment centres are ~2 m
                                        * apart, so a piece placed exactly at
                                        * its margin must not reject itself */

static vrx_scenery g_scenery;
static int g_ready;

/* Horizontal unit vector to the road's right, same frame as the mesh
 * builder (D-S3-17). */
static fx_vec3 segment_right(const vrx_track_segment *s)
{
    fx_vec3 t = { s->tangent[0], VRX_ZERO, s->tangent[2] };
    fx_vec3 y = { VRX_ZERO, VRX_ONE, VRX_ZERO };
    fx_vec3 r = fx_vec3_cross(t, y);
    fx_vec3_normalize(&r);
    return r;
}

/* Point `lateral` metres to the right of a segment centre. */
static vrx_scenery_point beside(const vrx_track_segment *s, fx32 lateral)
{
    fx_vec3 r = segment_right(s);
    vrx_scenery_point p;
    p.x = fx32_add(s->center[0], fx32_mul(r.x, lateral));
    p.z = fx32_add(s->center[2], fx32_mul(r.z, lateral));
    p.y = 0;
    return p;
}

/* 1 when p is at least `margin` beyond the road edge of every segment
 * (margin < 0: each segment's own barrier distance; then a segment more
 * than VRX_SCENERY_LEVEL_M above or below p is not in the way, S5-8). */
static int is_clear(vrx_scenery_point p, fx32 margin,
                    const vrx_track_segment *segs, uint16_t count)
{
    uint16_t i;
    for (i = 0; i < count; i++) {
        int64_t dx = (int64_t)p.x - segs[i].center[0];
        int64_t dz = (int64_t)p.z - segs[i].center[2];
        int64_t lim;
        if (margin < 0) {
            fx32 dy = fx32_sub(segs[i].center[1], p.y);
            if (dy > VRX_SCENERY_LEVEL_M || dy < -VRX_SCENERY_LEVEL_M) {
                continue;
            }
            lim = (int64_t)(segs[i].width >> 1) + segs[i].barrier -
                  CLEARANCE_SLACK;
        } else {
            lim = (int64_t)(segs[i].width >> 1) + margin - CLEARANCE_SLACK;
        }
        if (dx * dx + dz * dz < lim * lim) {
            return 0;
        }
    }
    return 1;
}

/* S5-8: world height of the underside of the lowest road passing at least
 * VRX_SCENERY_LEVEL_M above p, within its barrier; 0 when none. */
static fx32 roof_above(vrx_scenery_point p, const vrx_track_segment *segs,
                       uint16_t count)
{
    fx32 roof = 0;
    uint16_t i;
    for (i = 0; i < count; i++) {
        int64_t dx = (int64_t)p.x - segs[i].center[0];
        int64_t dz = (int64_t)p.z - segs[i].center[2];
        int64_t lim = (int64_t)(segs[i].width >> 1) + segs[i].barrier +
                      65536;
        if (fx32_sub(segs[i].center[1], p.y) > VRX_SCENERY_LEVEL_M &&
            dx * dx + dz * dz < lim * lim &&
            (roof == 0 || segs[i].center[1] < roof)) {
            roof = segs[i].center[1];
        }
    }
    return roof;
}

/* S5-8: p.y = the ground height at p, seen from segment `seg`. */
static void on_ground(vrx_scenery_point *p, uint16_t seg)
{
    fx32 pos[3];
    vrx_track_ground g;

    pos[0] = p->x;
    pos[1] = 0;
    pos[2] = p->z;
    p->y = 0;
    if (vrx_track_has_relief() && vrx_track_ground_at(pos, seg, &g)) {
        p->y = g.height;
    }
}

/* Segments that span at least `spacing` metres along the lap, on average;
 * 0 when they are longer than that. */
static uint16_t segments_per(fx32 spacing, const vrx_track_segment *segs,
                             uint16_t count)
{
    int64_t lap = 0;
    uint16_t i;

    for (i = 0; i < count; i++) {
        const vrx_track_segment *a = &segs[i];
        const vrx_track_segment *b = &segs[(i + 1) % count];
        fx_vec3 d = { fx32_sub(b->center[0], a->center[0]), 0,
                      fx32_sub(b->center[2], a->center[2]) };
        lap += fx_vec3_len(d);
    }
    return lap > 0 ? (uint16_t)(((int64_t)spacing * count) / lap) : 0;
}

/* Integer hash: scatters the trees the same way on every platform. */
static uint32_t scatter(uint32_t n)
{
    n = (n ^ 61u) ^ (n >> 16);
    n *= 9u;
    n ^= n >> 4;
    n *= 0x27d4eb2du;
    return n ^ (n >> 15);
}

VRX_SLOW_CODE int vrx_scenery_init(void)
{
    const vrx_track *trk = vrx_track_get();
    const vrx_track_segment *segs = vrx_track_segments();
    uint16_t count, step, tree_step, i;
    int side;

    g_ready = 0;
    vrx_raised_init(NULL);
    memset(&g_scenery, 0, sizeof g_scenery);
    if (trk == NULL || segs == NULL || trk->header.segment_count == 0) {
        return 0;
    }
    count = trk->header.segment_count;

    /* Barrier posts. */
    step = (uint16_t)((count + VRX_SCENERY_MAX_POSTS - 1) /
                      VRX_SCENERY_MAX_POSTS);
    if (step < POST_MIN_STEP) {
        step = POST_MIN_STEP;
    }
    i = segments_per(POST_SPACING_M, segs, count);
    step = i > step ? i : step;
    tree_step = segments_per(TREE_SPACING_M, segs, count);
    tree_step = tree_step > TREE_EVERY ? tree_step : TREE_EVERY;
    g_scenery.post_count = (uint16_t)(count / step);
    for (i = 0; i < g_scenery.post_count; i++) {
        const vrx_track_segment *s = &segs[i * step];
        fx32 off = fx32_add(s->width >> 1, s->barrier);
        for (side = 0; side < 2; side++) {
            vrx_scenery_point p = beside(s, side ? off : -off);
            on_ground(&p, (uint16_t)(i * step));
            g_scenery.post[side][i] = p;
            g_scenery.post_ok[side][i] = (uint8_t)is_clear(p, -1, segs, count);
            g_scenery.post_top[side][i] =
                vrx_track_has_relief() ? roof_above(p, segs, count) : 0;
        }
    }

    /* Trees: one candidate every few segments, side / distance / height
     * from the hash. */
    for (i = 0; i < count && g_scenery.tree_count < VRX_SCENERY_MAX_TREES;
         i = (uint16_t)(i + tree_step)) {
        /* The same trees whichever way the lap goes (D-REV-2). */
        const vrx_track_segment *s = &segs[vrx_track_forward_segment(i)];
        uint32_t h = scatter(i);
        /* 0..7 m beyond the minimum, 4..7 m tall (1/256 m steps) */
        fx32 off = (s->width >> 1) + VRX_SCENERY_TREE_MIN_M +
                   (fx32)(((h >> 1) % (7u * 256u)) << 8);
        vrx_scenery_point p = beside(
            s, ((h & 1u) != 0) != (vrx_track_reversed() != 0) ? off : -off);
        if (is_clear(p, VRX_SCENERY_TREE_MIN_M, segs, count)) {
            vrx_scenery_tree *t = &g_scenery.tree[g_scenery.tree_count++];
            t->x = p.x;
            t->z = p.z;
            t->height = (fx32)(4 * 65536) +
                        (fx32)(((h >> 12) % (3u * 256u)) << 8);
        }
    }

    /* Start gantry at checkpoint 0. */
    {
        const vrx_track_segment *s = &segs[trk->checkpoints[0]];
        fx32 half = s->width >> 1;
        fx32 off = fx32_add(half, VRX_SCENERY_GANTRY_M);
        g_scenery.gantry[0] = beside(s, -off);
        g_scenery.gantry[1] = beside(s, off);
        g_scenery.has_gantry =
            is_clear(g_scenery.gantry[0], VRX_SCENERY_GANTRY_M, segs, count) &&
            is_clear(g_scenery.gantry[1], VRX_SCENERY_GANTRY_M, segs, count);
    }

    vrx_raised_init(&g_scenery);
    g_ready = 1;
    return 1;
}

#ifdef VRX_SLOW_RAM_HEADER
/* The tables of all circuits are in the slow memory (D-LOW-1): a copy of the
 * loaded circuit's, which every picture reads. Room for Trial Mountain, the
 * largest. */
#define FAST_PROPS  125
#define FAST_POINTS 1052
#define FAST_FACES  709

static VRX_SLOW_CODE const vrx_props *fast_props(const vrx_props *props)
{
    static vrx_prop prop[FAST_PROPS];
    static vrx_prop_point point[FAST_POINTS];
    static vrx_prop_face face[FAST_FACES];
    static vrx_props copy;
    int points = 0, faces = 0, i;

    for (i = 0; i < props->count; i++) {
        const vrx_prop *p = &props->prop[i];
        int last_point = p->first_point + p->points;
        int last_face = p->first_face + p->faces;

        points = last_point > points ? last_point : points;
        faces = last_face > faces ? last_face : faces;
    }
    if (props->count > FAST_PROPS || points > FAST_POINTS ||
        faces > FAST_FACES) {
        return props; /* slower, but right */
    }
    memcpy(prop, props->prop, (size_t)props->count * sizeof *prop);
    memcpy(point, props->point, (size_t)points * sizeof *point);
    memcpy(face, props->face, (size_t)faces * sizeof *face);
    copy = *props;
    copy.prop = prop;
    copy.point = point;
    copy.face = face;
    return &copy;
}
#else
#define fast_props(props) (props)
#endif

VRX_SLOW_CODE void vrx_scenery_add_props(const vrx_props *props)
{
    int i, k, kept = 0, next = 0;

    if (!g_ready) {
        return;
    }
    g_scenery.props = fast_props(props);
    for (k = 0; k < props->gaps; k++) {
        const vrx_props_gap *g = &props->gap[k];

        for (i = g->first; i <= g->last && i < g_scenery.post_count; i++) {
            /* Reversed: the other side, counted the other way round. */
            int side = vrx_track_reversed() ? 1 - g->side : g->side;
            int post = vrx_track_reversed() && i > 0
                           ? g_scenery.post_count - i : i;

            g_scenery.posts_replaced += g_scenery.post_ok[side][post];
            g_scenery.post_ok[side][post] = 0;
        }
    }
    for (i = 0; i < g_scenery.tree_count; i++) {
        vrx_scenery_tree t = g_scenery.tree[i];

        if (next < props->trees && props->tree[next] == i) {
            next++;
            continue;
        }
        t.autumn = props->autumn ? (uint8_t)(1 + (i * 7 + (i >> 2)) % 5) : 0;
        g_scenery.tree[kept++] = t;
    }
    g_scenery.tree_count = (uint16_t)kept;
    vrx_raised_init(&g_scenery); /* the trees have moved up */
}

const vrx_scenery *vrx_scenery_get(void)
{
    return g_ready ? &g_scenery : NULL;
}
