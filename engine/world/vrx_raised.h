#ifndef VRX_WORLD_VRX_RAISED_H
#define VRX_WORLD_VRX_RAISED_H

/* The raised stretch of a circuit - ramps and bridge - for drawing without
 * a depth buffer (D-S5-30).
 *
 * The stretch is straight, so seen from above it fills a rectangle: `along`
 * from along[0] to along[count], `across` from -half to +half. Anything
 * outside lies beyond at least one of the four sides. If the camera is
 * beyond the same side, that thing cannot be hidden by the raised road and
 * is drawn after it; if not, it cannot hide the raised road and is drawn
 * before it. What is inside the rectangle is on the road or under it.
 *
 * One stretch per circuit: the longest. Placed by vrx_scenery_init, which
 * every circuit load runs. Fixed point, no heap, no I/O. */

#include <stdint.h>

#include "math/fx32.h"
#include "world/vrx_scenery.h"

/* A road whose centre is higher than this is drawn as raised (m). Above the
 * banked loops of the figure 8 (0.55 m). */
#define VRX_RAISED_MIN_M ((fx32)52429) /* 0.8 m */

/* Two panels of the barrier, four segments of the road. */
#define VRX_RAISED_POSTS      2
#define VRX_RAISED_SEGMENTS   4
#define VRX_RAISED_MAX_BLOCKS 64

/* Sides of the rectangle that a point is beyond; 0 = inside. */
enum {
    VRX_RAISED_BEFORE = 1, VRX_RAISED_PAST = 2, /* along */
    VRX_RAISED_LEFT = 4, VRX_RAISED_RIGHT = 8,  /* across */
    VRX_RAISED_PART = 16 /* a panel of the raised road's own barrier */
};

typedef struct vrx_raised {
    int count;         /* blocks, in driving order; 0 = none */
    int first_post;    /* of block 0, even */
    int first_segment; /* of block 0 */
    fx32 origin[2];    /* x, z */
    fx32 dir[2];       /* unit x, z; across is to the right of it */
    fx32 half;         /* m, centre line to the barrier */
    fx32 highest;      /* m, highest post or wall of the circuit */
    fx32 along[VRX_RAISED_MAX_BLOCKS + 1];  /* block ends, rising */
    fx32 height[VRX_RAISED_MAX_BLOCKS + 1]; /* of the road there */
    int open_first, open_last; /* blocks over another road; first > last: none */
    /* Post k of the stretch (from first_post) stands over another road. */
    uint8_t open[2][VRX_RAISED_MAX_BLOCKS * VRX_RAISED_POSTS + 1];
    /* The same halfway to the next post, where the bank may end. */
    uint8_t open_half[2][VRX_RAISED_MAX_BLOCKS * VRX_RAISED_POSTS + 1];
    /* Sides for the panel from post i to the next one, and for each tree. */
    uint8_t panel[2][VRX_SCENERY_MAX_POSTS];
    uint8_t tree[VRX_SCENERY_MAX_TREES];
} vrx_raised;

/* Find the stretch; called by vrx_scenery_init when the posts and trees are
 * placed. */
void vrx_raised_init(const vrx_scenery *scn);

/* NULL when the circuit has none. */
const vrx_raised *vrx_raised_get(void);

/* Where a point is along and across the stretch (m). */
void vrx_raised_place(const vrx_raised *r, fx32 x, fx32 z, fx32 *along,
                      fx32 *across);

/* VRX_RAISED_* sides for such a place. */
int vrx_raised_sides(const vrx_raised *r, fx32 along, fx32 across);

/* The block at `along`, clamped to 0 .. count - 1. */
int vrx_raised_block(const vrx_raised *r, fx32 along);

#endif /* VRX_WORLD_VRX_RAISED_H */
