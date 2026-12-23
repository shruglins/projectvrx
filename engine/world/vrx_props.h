#ifndef VRX_WORLD_VRX_PROPS_H
#define VRX_WORLD_VRX_PROPS_H

/* Large scenery of a circuit (D-SCN-1): grandstands, rock walls, mountains,
 * buildings. Looks only: physics never reads it, and everything stands at or
 * beyond the barrier line, where the car stops anyway. The tables are made by
 * tools/gen_props.py; the PC and the Saturn draw the same ones.
 *
 * A prop is a small mesh with shared corners. Its faces are in drawing order
 * (what can hide another face comes later), so a prop needs no sorting
 * inside. Far away it is drawn with fewer faces. */

#include <stdint.h>

#include "math/fx32.h"

typedef struct vrx_prop_point {
    int16_t x, y, z; /* cm; x and z from the prop's centre, y from 0 */
} vrx_prop_point;

enum {
    VRX_PROP_NEAR = 1,     /* drawn when the camera is near the prop */
    VRX_PROP_DISTANT = 2,  /* drawn when it is not */
    VRX_PROP_TWO_SIDED = 4 /* seen from behind too */
};

typedef struct vrx_prop_face {
    uint8_t v[4];   /* corners from the prop's first; the last may repeat */
    int16_t n[3];   /* outward unit normal, 1 = 16384 */
    uint16_t color; /* colour word (vrx_palette.h), shade included */
    uint8_t flags;  /* VRX_PROP_* */
} vrx_prop_face;

typedef enum vrx_prop_kind {
    VRX_PROP_BLOCK = 0, /* a compact thing: a house, a mast */
    VRX_PROP_WALL,      /* long, with the road before its front */
    VRX_PROP_TUNNEL,    /* the road goes through it */
    VRX_PROP_BACKDROP   /* mountains round the circuit, behind it all */
} vrx_prop_kind;

/* Seen from above a prop fits in a rectangle: `front` points out of its
 * front, half_depth along that, half_width across it. */
typedef struct vrx_prop {
    fx32 x, z;         /* m, centre */
    fx32 reach;        /* m, from the centre to the furthest corner */
    fx32 lod;          /* m, `distant` faces from this far on */
    fx32 top;          /* m, height of the highest corner */
    fx32 half_width, half_depth;
    int16_t front[2];  /* unit x, z, 1 = 16384 */
    uint16_t first_point, first_face;
    uint8_t points, faces;
    uint8_t kind;      /* vrx_prop_kind */
} vrx_prop;

/* Barrier posts first .. last of a side that rock stands in for. */
typedef struct vrx_props_gap {
    uint8_t side;
    uint16_t first, last;
} vrx_props_gap;

typedef struct vrx_props {
    const vrx_prop *prop;
    const vrx_prop_point *point;
    const vrx_prop_face *face;
    const vrx_props_gap *gap;
    const uint8_t *tree; /* trees that make room, rising */
    uint16_t count;
    uint8_t gaps, trees;
    uint8_t autumn; /* trees in autumn colours */
} vrx_props;

#define VRX_PROPS_MAX 160        /* props of a circuit */
#define VRX_PROPS_MAX_POINTS 32  /* corners of a prop */

/* Is the camera at pos so far away that the simple faces do? */
int vrx_prop_is_distant(const vrx_prop *p, const fx32 pos[3]);

/* Can the prop hide something at (x, z) from a camera at pos? Not when both
 * are beyond the same side of its rectangle, or both on the road through a
 * tunnel. Without a depth buffer: 1 = draw the thing before the prop. */
int vrx_prop_hides(const vrx_prop *p, const fx32 pos[3], fx32 x, fx32 z);

/* The same for many points and one camera (D-SFD-3): what depends on the
 * camera is worked out once. */
typedef struct vrx_prop_watch {
    fx32 x, z;
    int32_t front[2];            /* 1 = 65536: a shift by 16 is one step */
    fx32 half_width, half_depth; /* that count */
    int8_t across, ahead; /* past which end of them the camera is, 0 none */
    uint8_t kind;
} vrx_prop_watch;

void vrx_prop_watch_set(vrx_prop_watch *w, const vrx_prop *p,
                        const fx32 pos[3]);
int vrx_prop_watch_hides(const vrx_prop_watch *w, fx32 x, fx32 z);

/* Is (x, z) on the prop, or less than `margin` from it? */
int vrx_prop_covers(const vrx_prop *p, fx32 x, fx32 z, fx32 margin);

/* Does the prop stand in the way of the line between two points? */
int vrx_prop_blocks(const vrx_prop *p, const fx32 from[3], const fx32 to[3]);

/* The camera at pos from the prop's centre, cm. */
void vrx_prop_eye(const vrx_prop *p, const fx32 pos[3], int32_t eye[3]);

/* 1 when such a camera sees face f. point: the prop's corners. */
int vrx_prop_faces(const vrx_prop_face *f, const vrx_prop_point *point,
                   const int32_t eye[3]);

#endif /* VRX_WORLD_VRX_PROPS_H */
