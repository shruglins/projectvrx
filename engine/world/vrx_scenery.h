#ifndef VRX_WORLD_VRX_SCENERY_H
#define VRX_WORLD_VRX_SCENERY_H

/* Basic scenery placement derived from the track segments (S3d, D-S3-47):
 * barrier posts marking the track boundary, trees, and a start gantry.
 * Placement only - the render core builds the mesh. Visual only: physics
 * never reads this. fx32, deterministic, no heap, no I/O. */

#include <stdint.h>

#include "math/fx32.h"

/* Distances beyond the road edge (width/2), m Q16.16. The car's CoM stops
 * 8 m beyond the edge (S3b-5); everything here is outside that. */
#define VRX_SCENERY_BARRIER_M    ((fx32)(9 * 65536))
#define VRX_SCENERY_GANTRY_M     ((fx32)753664)        /* 11.5 m */
#define VRX_SCENERY_TREE_MIN_M   ((fx32)(13 * 65536))
#define VRX_SCENERY_TREE_RADIUS  ((fx32)98304)         /* crown, 1.5 m */

#define VRX_SCENERY_MAX_POSTS 512 /* per side */
#define VRX_SCENERY_MAX_TREES 128

typedef struct vrx_scenery_point {
    fx32 x, z; /* m, world */
} vrx_scenery_point;

typedef struct vrx_scenery_tree {
    fx32 x, z;   /* m, world */
    fx32 height; /* m */
} vrx_scenery_tree;

typedef struct vrx_scenery {
    /* Barrier posts, side 0 = left, 1 = right; post i of a side connects to
     * post (i + 1) % post_count. post_ok = 0 marks a dropped post: panels
     * touching it are not drawn. */
    uint16_t post_count; /* per side */
    vrx_scenery_point post[2][VRX_SCENERY_MAX_POSTS];
    uint8_t post_ok[2][VRX_SCENERY_MAX_POSTS];

    uint16_t tree_count;
    vrx_scenery_tree tree[VRX_SCENERY_MAX_TREES];

    int has_gantry;
    vrx_scenery_point gantry[2]; /* left and right leg */
    vrx_scenery_point line[4];   /* start line corners: near L, near R,
                                  * far R, far L */
} vrx_scenery;

/* Place the scenery for the current track singleton. Call after every
 * vrx_track_init. Returns 1 on success, 0 (and no scenery) without a
 * track. */
int vrx_scenery_init(void);

/* The placed scenery; NULL until a successful vrx_scenery_init. */
const vrx_scenery *vrx_scenery_get(void);

#endif /* VRX_WORLD_VRX_SCENERY_H */
