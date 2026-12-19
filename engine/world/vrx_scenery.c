/* Scenery placement (S3d, D-S3-47). See vrx_scenery.h. */

#include "world/vrx_scenery.h"

#include <string.h>

#include "math/fx_vec3.h"
#include "world/vrx_track.h"

#define TREE_EVERY      7              /* segments between tree candidates */
#define POST_MIN_STEP   2              /* segments between barrier posts */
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
    return p;
}

/* 1 when p is at least `margin` beyond the road edge of every segment. */
static int is_clear(vrx_scenery_point p, fx32 margin,
                    const vrx_track_segment *segs, uint16_t count)
{
    uint16_t i;
    for (i = 0; i < count; i++) {
        int64_t dx = (int64_t)p.x - segs[i].center[0];
        int64_t dz = (int64_t)p.z - segs[i].center[2];
        int64_t lim = (int64_t)(segs[i].width >> 1) + margin -
                      CLEARANCE_SLACK;
        if (dx * dx + dz * dz < lim * lim) {
            return 0;
        }
    }
    return 1;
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

int vrx_scenery_init(void)
{
    const vrx_track *trk = vrx_track_get();
    const vrx_track_segment *segs = vrx_track_segments();
    uint16_t count, step, i;
    int side;

    g_ready = 0;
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
    g_scenery.post_count = (uint16_t)(count / step);
    for (i = 0; i < g_scenery.post_count; i++) {
        const vrx_track_segment *s = &segs[i * step];
        fx32 off = fx32_add(s->width >> 1, VRX_SCENERY_BARRIER_M);
        for (side = 0; side < 2; side++) {
            vrx_scenery_point p = beside(s, side ? off : -off);
            g_scenery.post[side][i] = p;
            g_scenery.post_ok[side][i] =
                (uint8_t)is_clear(p, VRX_SCENERY_BARRIER_M, segs, count);
        }
    }

    /* Trees: one candidate every few segments, side / distance / height
     * from the hash. */
    for (i = 0; i < count && g_scenery.tree_count < VRX_SCENERY_MAX_TREES;
         i = (uint16_t)(i + TREE_EVERY)) {
        const vrx_track_segment *s = &segs[i];
        uint32_t h = scatter(i);
        /* 0..7 m beyond the minimum, 4..7 m tall (1/256 m steps) */
        fx32 off = (s->width >> 1) + VRX_SCENERY_TREE_MIN_M +
                   (fx32)(((h >> 1) % (7u * 256u)) << 8);
        vrx_scenery_point p = beside(s, (h & 1u) ? off : -off);
        if (is_clear(p, VRX_SCENERY_TREE_MIN_M, segs, count)) {
            vrx_scenery_tree *t = &g_scenery.tree[g_scenery.tree_count++];
            t->x = p.x;
            t->z = p.z;
            t->height = (fx32)(4 * 65536) +
                        (fx32)(((h >> 12) % (3u * 256u)) << 8);
        }
    }

    /* Start gantry and start line at checkpoint 0. */
    {
        const vrx_track_segment *s = &segs[trk->checkpoints[0]];
        fx32 half = s->width >> 1;
        fx32 off = fx32_add(half, VRX_SCENERY_GANTRY_M);
        g_scenery.gantry[0] = beside(s, -off);
        g_scenery.gantry[1] = beside(s, off);
        g_scenery.has_gantry =
            is_clear(g_scenery.gantry[0], VRX_SCENERY_GANTRY_M, segs, count) &&
            is_clear(g_scenery.gantry[1], VRX_SCENERY_GANTRY_M, segs, count);
        g_scenery.line[0] = beside(s, -half);
        g_scenery.line[1] = beside(s, half);
        g_scenery.line[2] = g_scenery.line[1];
        g_scenery.line[3] = g_scenery.line[0];
        /* 1 m long along the direction of travel */
        g_scenery.line[2].x += s->tangent[0];
        g_scenery.line[2].z += s->tangent[2];
        g_scenery.line[3].x += s->tangent[0];
        g_scenery.line[3].z += s->tangent[2];
    }

    g_ready = 1;
    return 1;
}

const vrx_scenery *vrx_scenery_get(void)
{
    return g_ready ? &g_scenery : NULL;
}
