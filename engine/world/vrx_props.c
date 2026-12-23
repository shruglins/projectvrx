/* Large scenery (D-SCN-1). See vrx_props.h. */

#include "world/vrx_props.h"

/* Something this little inside the rectangle still stands before it: the
 * barrier runs along the foot of the rocks. */
#define EDGE ((fx32)49152) /* 0.75 m */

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

/* Are a and b both past the same end of -half .. half? */
static int same_side(fx32 a, fx32 b, fx32 half)
{
    return (a > half && b > half) || (a < -half && b < -half);
}

int vrx_prop_hides(const vrx_prop *p, const fx32 pos[3], fx32 x, fx32 z)
{
    fx32 cam_across, cam_ahead, across, ahead, half;

    if (p->kind == VRX_PROP_BACKDROP) {
        return 0;
    }
    place(p, pos[0], pos[2], &cam_across, &cam_ahead);
    place(p, x, z, &across, &ahead);
    if (p->kind == VRX_PROP_TUNNEL) {
        /* The rock beside the road is as thick as half the road. */
        half = p->half_width / 2;
        if (cam_across < half && cam_across > -half && across < half &&
            across > -half) {
            return 0;
        }
        return !same_side(cam_across, across, half);
    }
    return !same_side(cam_ahead, ahead, p->half_depth - EDGE) &&
           !same_side(cam_across, across, p->half_width - EDGE);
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

void vrx_prop_eye(const vrx_prop *p, const fx32 pos[3], int32_t eye[3])
{
    eye[0] = (int32_t)(((int64_t)(pos[0] - p->x) * 100) >> 16);
    eye[1] = (int32_t)(((int64_t)pos[1] * 100) >> 16);
    eye[2] = (int32_t)(((int64_t)(pos[2] - p->z) * 100) >> 16);
}

int vrx_prop_faces(const vrx_prop_face *f, const vrx_prop_point *point,
                   const int32_t eye[3])
{
    const vrx_prop_point *a = &point[f->v[0]];

    return (f->flags & VRX_PROP_TWO_SIDED) ||
           (int64_t)f->n[0] * (eye[0] - a->x) +
                   (int64_t)f->n[1] * (eye[1] - a->y) +
                   (int64_t)f->n[2] * (eye[2] - a->z) >
               0;
}
