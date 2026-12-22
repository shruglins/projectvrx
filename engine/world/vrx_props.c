/* Large scenery (D-SCN-1). See vrx_props.h. */

#include "world/vrx_props.h"

#define CM_FX(c) ((fx32)(((int64_t)(c) * 65536) / 100))

int vrx_prop_is_distant(const vrx_prop *p, const fx32 pos[3])
{
    /* 1/16 m is plenty and keeps the squares in 32 bits. */
    int32_t dx = (p->x - pos[0]) >> 12, dz = (p->z - pos[2]) >> 12;
    int32_t dy = pos[1] >> 12, lod = p->lod >> 12;

    return dx * dx + dy * dy + dz * dz > lod * lod;
}

/* Where a point is in the prop's rectangle: along its front, m. */
static void place(const vrx_prop *p, fx32 x, fx32 z, fx32 *across,
                  fx32 *ahead)
{
    int64_t dx = (int64_t)x - p->x, dz = (int64_t)z - p->z;

    *ahead = (fx32)((dx * p->front[0] + dz * p->front[1]) >> 14);
    *across = (fx32)((dx * p->front[1] - dz * p->front[0]) >> 14);
}

int vrx_prop_side(const vrx_prop *p, fx32 x, fx32 z)
{
    fx32 across, ahead;

    if (p->kind != VRX_PROP_WALL && p->kind != VRX_PROP_TUNNEL) {
        return 1;
    }
    place(p, x, z, &across, &ahead);
    if (p->kind == VRX_PROP_WALL) {
        return ahead > p->half_depth;
    }
    /* front looks along the road; the rock is as thick as the road's half. */
    return across < p->half_width / 2 && across > -p->half_width / 2;
}

int vrx_prop_covers(const vrx_prop *p, fx32 x, fx32 z, fx32 margin)
{
    fx32 across, ahead;

    if (p->kind == VRX_PROP_BACKDROP) {
        return 0;
    }
    place(p, x, z, &across, &ahead);
    across = across < 0 ? -across : across;
    ahead = ahead < 0 ? -ahead : ahead;
    return across < p->half_width + margin && ahead < p->half_depth + margin;
}

/* Narrows the stretch *t0 .. *t1 (0 .. 1) of a line from a to b to where it
 * is within -half .. half; 0 when nothing is left. */
static int narrow(fx32 a, fx32 b, fx32 half, fx32 *t0, fx32 *t1)
{
    int64_t d = (int64_t)b - a;
    int64_t in, out;

    if (d == 0) {
        return a > -half && a < half;
    }
    in = (((int64_t)(d > 0 ? -half : half) - a) * 65536) / d;
    out = (((int64_t)(d > 0 ? half : -half) - a) * 65536) / d;
    *t0 = in > *t0 ? (fx32)(in > 65536 ? 65537 : in) : *t0;
    *t1 = out < *t1 ? (fx32)(out < 0 ? -1 : out) : *t1;
    return *t0 < *t1;
}

int vrx_prop_blocks(const vrx_prop *p, const fx32 from[3], const fx32 to[3])
{
    fx32 a[2], b[2], t0 = 0, t1 = VRX_ONE, low;

    if (p->kind == VRX_PROP_BACKDROP) {
        return 0;
    }
    place(p, from[0], from[2], &a[0], &a[1]);
    place(p, to[0], to[2], &b[0], &b[1]);
    if (!narrow(a[0], b[0], p->half_width, &t0, &t1) ||
        !narrow(a[1], b[1], p->half_depth, &t0, &t1)) {
        return 0;
    }
    /* The lowest point of the line over the prop. */
    low = from[1] + (fx32)(((int64_t)(to[1] - from[1]) *
                            (to[1] < from[1] ? t1 : t0)) >> 16);
    return low < p->top;
}

int vrx_prop_faces(const vrx_prop *p, const vrx_prop_face *f,
                   const vrx_prop_point *point, const fx32 pos[3])
{
    const vrx_prop_point *a = &point[p->first_point + f->v[0]];

    if (f->flags & VRX_PROP_TWO_SIDED) {
        return 1;
    }
    return (int64_t)f->n[0] * (pos[0] - p->x - CM_FX(a->x)) +
               (int64_t)f->n[1] * (pos[1] - CM_FX(a->y)) +
               (int64_t)f->n[2] * (pos[2] - p->z - CM_FX(a->z)) >
           0;
}
