/* Ramps and bridge as one straight stretch (D-S5-30). See vrx_raised.h. */

#include "world/vrx_raised.h"

#include <stddef.h>
#include <string.h>

#include "core/vrx_slow_ram.h"
#include "math/fx_vec3.h"
#include "world/vrx_track.h"

static vrx_raised g_raised;

/* The centre line may bend this far from a straight line (m). */
#define STRAIGHT_M VRX_HALF

const vrx_raised *vrx_raised_get(void)
{
    /* A flat track loaded without its scenery leaves the old one here. */
    return g_raised.count > 0 && vrx_track_has_relief() ? &g_raised : NULL;
}

void vrx_raised_place(const vrx_raised *r, fx32 x, fx32 z, fx32 *along,
                      fx32 *across)
{
    int64_t dx = (int64_t)x - r->origin[0], dz = (int64_t)z - r->origin[1];

    *along = (fx32)((dx * r->dir[0] + dz * r->dir[1]) >> 16);
    *across = (fx32)((dx * r->dir[1] - dz * r->dir[0]) >> 16);
}

int vrx_raised_sides(const vrx_raised *r, fx32 along, fx32 across)
{
    return (along < r->along[0] ? VRX_RAISED_BEFORE : 0) |
           (along > r->along[r->count] ? VRX_RAISED_PAST : 0) |
           (across < -r->half ? VRX_RAISED_LEFT : 0) |
           (across > r->half ? VRX_RAISED_RIGHT : 0);
}

int vrx_raised_block(const vrx_raised *r, fx32 along)
{
    int k = 0;

    while (k < r->count - 1 && along > r->along[k + 1]) {
        k++;
    }
    return k;
}

/* Does another road pass more than VRX_SCENERY_LEVEL_M below p? */
static int over_road(const vrx_scenery_point *p,
                     const vrx_track_segment *segs, int n)
{
    int i;

    for (i = 0; i < n; i++) {
        int64_t dx = (int64_t)p->x - segs[i].center[0];
        int64_t dz = (int64_t)p->z - segs[i].center[2];
        int64_t lim = (int64_t)(segs[i].width >> 1) + segs[i].barrier +
                      VRX_ONE;

        if (p->y - segs[i].center[1] > VRX_SCENERY_LEVEL_M &&
            dx * dx + dz * dz < lim * lim) {
            return 1;
        }
    }
    return 0;
}

/* Is any road of block b (four segments and the end of the last) raised? */
static int is_raised(const vrx_track_segment *segs, int n, int b)
{
    int i;

    for (i = 0; i <= VRX_RAISED_SEGMENTS; i++) {
        if (segs[(b * VRX_RAISED_SEGMENTS + i) % n].center[1] >
            VRX_RAISED_MIN_M) {
            return 1;
        }
    }
    return 0;
}

static int sides_at(const vrx_raised *r, fx32 x, fx32 z)
{
    fx32 along, across;

    vrx_raised_place(r, x, z, &along, &across);
    return vrx_raised_sides(r, along, across);
}

VRX_SLOW_CODE void vrx_raised_init(const vrx_scenery *scn)
{
    const vrx_track *trk = vrx_track_get();
    const vrx_track_segment *segs = vrx_track_segments();
    vrx_raised *r = &g_raised;
    int n, blocks, b, run = 0, best = 0, first = 0, i, k, side;
    fx_vec3 dir;

    memset(r, 0, sizeof *r);
    if (scn == NULL || trk == NULL || !vrx_track_has_relief()) {
        return;
    }
    n = trk->header.segment_count;
    blocks = n / VRX_RAISED_SEGMENTS;
    if (scn->post_count * 2 != n || n % VRX_RAISED_SEGMENTS != 0) {
        return; /* a very long circuit: a post every three segments or more */
    }
    /* The longest run of raised blocks; twice round finds one across the
     * start line. */
    for (b = 0; b < 2 * blocks; b++) {
        run = is_raised(segs, n, b % blocks) ? run + 1 : 0;
        if (run > best && run <= blocks) {
            best = run;
            first = b - run + 1;
        }
    }
    if (best == 0 || best > VRX_RAISED_MAX_BLOCKS) {
        return;
    }
    first %= blocks;
    r->first_segment = first * VRX_RAISED_SEGMENTS;
    r->first_post = first * VRX_RAISED_POSTS;
    {
        const fx32 *a = segs[r->first_segment].center;
        const fx32 *z = segs[(r->first_segment + best * VRX_RAISED_SEGMENTS) %
                             n].center;

        dir.x = z[0] - a[0];
        dir.y = VRX_ZERO;
        dir.z = z[2] - a[2];
        fx_vec3_normalize(&dir);
        r->origin[0] = a[0];
        r->origin[1] = a[2];
        r->dir[0] = dir.x;
        r->dir[1] = dir.z;
    }
    for (b = 0; b <= best; b++) {
        const fx32 *c = segs[(r->first_segment + b * VRX_RAISED_SEGMENTS) % n]
                            .center;
        fx32 across;

        vrx_raised_place(r, c[0], c[2], &r->along[b], &across);
        r->height[b] = c[1];
        if (across > STRAIGHT_M || across < -STRAIGHT_M ||
            (b > 0 && r->along[b] <= r->along[b - 1])) {
            return; /* not straight: drawn like the other roads */
        }
    }
    for (side = 0; side < 2; side++) {
        for (k = 0; k <= best * VRX_RAISED_POSTS; k++) {
            const vrx_scenery_point *p =
                &scn->post[side][(r->first_post + k) % scn->post_count];
            fx32 along, across;

            vrx_raised_place(r, p->x, p->z, &along, &across);
            across = across < 0 ? -across : across;
            r->half = across > r->half ? across : r->half;
            r->open[side][k] = (uint8_t)over_road(p, segs, n);
            {
                const vrx_scenery_point *q =
                    &scn->post[side][(r->first_post + k + 1) %
                                     scn->post_count];
                vrx_scenery_point half;

                half.x = (p->x >> 1) + (q->x >> 1);
                half.y = (p->y >> 1) + (q->y >> 1);
                half.z = (p->z >> 1) + (q->z >> 1);
                r->open_half[side][k] = (uint8_t)over_road(&half, segs, n);
            }
        }
        for (i = 0; i < scn->post_count; i++) {
            fx32 top = scn->post_top[side][i] != 0
                           ? scn->post_top[side][i] : scn->post[side][i].y;

            r->highest = top > r->highest ? top : r->highest;
        }
    }
    r->open_first = best;
    r->open_last = -1;
    for (k = 0; k <= best * VRX_RAISED_POSTS; k++) {
        if (r->open[0][k] || r->open[1][k]) {
            /* A post between two blocks belongs to both. */
            b = k / VRX_RAISED_POSTS;
            i = (k + VRX_RAISED_POSTS - 1) / VRX_RAISED_POSTS - 1;
            r->open_first = i < r->open_first ? (i < 0 ? 0 : i)
                                              : r->open_first;
            r->open_last = b < best ? b : best - 1;
        }
    }
    r->half += VRX_ONE / 16;
    r->count = best;

    for (side = 0; side < 2; side++) {
        for (i = 0; i < scn->post_count; i++) {
            const vrx_scenery_point *a = &scn->post[side][i];
            const vrx_scenery_point *z =
                &scn->post[side][(i + 1) % scn->post_count];

            k = (i - r->first_post + scn->post_count) % scn->post_count;
            r->panel[side][i] =
                k < best * VRX_RAISED_POSTS
                    ? VRX_RAISED_PART
                    : (uint8_t)sides_at(r, (a->x >> 1) + (z->x >> 1),
                                        (a->z >> 1) + (z->z >> 1));
        }
    }
    for (i = 0; i < scn->tree_count; i++) {
        r->tree[i] = (uint8_t)sides_at(r, scn->tree[i].x, scn->tree[i].z);
    }
}
