#ifndef VRX_WORLD_VRX_SCENERY_H
#define VRX_WORLD_VRX_SCENERY_H

/* Basic scenery placement derived from the track segments (S3d, D-S3-47):
 * barrier posts marking the track boundary, trees, and a start gantry.
 * Placement only - the render core builds the mesh. Visual only: physics
 * never reads this. fx32, deterministic, no heap, no I/O. */

#include <stdint.h>

#include "math/fx32.h"
#include "world/vrx_props.h"
#include "world/vrx_track.h"

/* Distances beyond the road edge (width/2), m Q16.16. The barrier is
 * drawn exactly where physics stops the car (D-S3-34), at each segment's
 * own barrier distance (S5-8); everything else is outside it. */
#define VRX_SCENERY_BARRIER_M    VRX_TRACK_BARRIER_MARGIN
/* S5-8: roads this far apart in height do not hide each other's barrier
 * posts (bridge over tunnel), and a road at least this much higher
 * makes a post below it a tunnel wall. */
#define VRX_SCENERY_LEVEL_M      ((fx32)(3 * 65536))
#define VRX_SCENERY_GANTRY_M     ((fx32)753664)        /* 11.5 m */
#define VRX_SCENERY_TREE_MIN_M   ((fx32)(13 * 65536))
#define VRX_SCENERY_TREE_RADIUS  ((fx32)98304)         /* crown, 1.5 m */

#define VRX_SCENERY_MAX_POSTS 512 /* per side */
#define VRX_SCENERY_MAX_TREES 128

typedef struct vrx_scenery_point {
    fx32 x, z; /* m, world */
    fx32 y;    /* m, ground height there (S5-8; 0 on a flat circuit) */
} vrx_scenery_point;

/* Barrier posts in groups (D-SFD-1), so that the drawing can leave out most of
 * the circuit with a few tests: group g of a side is posts
 * g * VRX_SCENERY_GROUP_POSTS on, and the first post of the next group. */
#define VRX_SCENERY_GROUP_POSTS 16
#define VRX_SCENERY_POST_GROUPS \
    (VRX_SCENERY_MAX_POSTS / VRX_SCENERY_GROUP_POSTS)

typedef struct vrx_scenery_group {
    fx32 x, z;  /* m, world */
    fx32 reach; /* no post is further from there, seen from above */
} vrx_scenery_group;

typedef struct vrx_scenery_tree {
    fx32 x, z;   /* m, world */
    fx32 height; /* m */
    uint8_t autumn; /* 0 = green, 1 .. 5 = leaf colour (D-SCN-1) */
} vrx_scenery_tree;

typedef struct vrx_scenery {
    /* Barrier posts, side 0 = left, 1 = right; post i of a side connects to
     * post (i + 1) % post_count. post_ok = 0 marks a dropped post: panels
     * touching it are not drawn. */
    uint16_t post_count; /* per side */
    vrx_scenery_point post[2][VRX_SCENERY_MAX_POSTS];
    uint8_t post_ok[2][VRX_SCENERY_MAX_POSTS];
    /* S5-8: a post under a higher road (the tunnel under a bridge) is a
     * wall up to post_top (m, world height); 0 = an ordinary barrier. */
    fx32 post_top[2][VRX_SCENERY_MAX_POSTS];
    vrx_scenery_group post_group[2][VRX_SCENERY_POST_GROUPS];

    uint16_t tree_count;
    vrx_scenery_tree tree[VRX_SCENERY_MAX_TREES];

    int has_gantry;
    vrx_scenery_point gantry[2]; /* left and right leg */

    /* Large scenery (D-SCN-1), NULL = none. */
    const vrx_props *props;
    uint16_t posts_replaced; /* barrier posts that rock stands in for */
} vrx_scenery;

/* Place the scenery for the current track singleton. Call after every
 * vrx_track_init. Returns 1 on success, 0 (and no scenery) without a
 * track. */
int vrx_scenery_init(void);

/* Add a circuit's large scenery after vrx_scenery_init: drops the posts and
 * trees it replaces and colours the trees. */
void vrx_scenery_add_props(const vrx_props *props);

/* The placed scenery; NULL until a successful vrx_scenery_init. */
const vrx_scenery *vrx_scenery_get(void);

#endif /* VRX_WORLD_VRX_SCENERY_H */
