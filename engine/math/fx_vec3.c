#include "math/fx_vec3.h"

/* Wide-intermediate dot helper: three Q32.32 products converted with a
 * single round-to-nearest. Each product fits int64 (|p| <= (2^31-1)^2),
 * but their sum can leave int64 range for extreme components; in that case
 * the true sum lies far outside Q16.16 range and the result saturates -
 * fx32_from_q64_sum3 handles this without ever overflowing. */
static fx32 vrx_vec3_dot_wide(fx_vec3 a, fx_vec3 b)
{
    return fx32_from_q64_sum3((int64_t)a.x * (int64_t)b.x,
                              (int64_t)a.y * (int64_t)b.y,
                              (int64_t)a.z * (int64_t)b.z);
}

fx_vec3 fx_vec3_add(fx_vec3 a, fx_vec3 b)
{
    fx_vec3 r;
    r.x = fx32_add(a.x, b.x);
    r.y = fx32_add(a.y, b.y);
    r.z = fx32_add(a.z, b.z);
    return r;
}

fx_vec3 fx_vec3_sub(fx_vec3 a, fx_vec3 b)
{
    fx_vec3 r;
    r.x = fx32_sub(a.x, b.x);
    r.y = fx32_sub(a.y, b.y);
    r.z = fx32_sub(a.z, b.z);
    return r;
}

fx_vec3 fx_vec3_scale(fx_vec3 v, fx32 s)
{
    fx_vec3 r;
    r.x = fx32_mul(v.x, s);
    r.y = fx32_mul(v.y, s);
    r.z = fx32_mul(v.z, s);
    return r;
}

fx32 fx_vec3_dot(fx_vec3 a, fx_vec3 b)
{
    return vrx_vec3_dot_wide(a, b);
}

fx_vec3 fx_vec3_cross(fx_vec3 a, fx_vec3 b)
{
    /* Left-handed convention (docs/coordinate_system.md): +X cross +Y = -Z,
     * i.e. the negation of the standard right-handed algebraic form. Each
     * component is a DIFFERENCE of two Q32.32 products, so it always fits
     * int64 (|c| <= 2 * (2^31-1)^2 < INT64_MAX - 2^15) and the rounding
     * bias in fx32_from_q32 cannot overflow. */
    fx_vec3 r;
    int64_t cx = (int64_t)a.z * (int64_t)b.y - (int64_t)a.y * (int64_t)b.z;
    int64_t cy = (int64_t)a.x * (int64_t)b.z - (int64_t)a.z * (int64_t)b.x;
    int64_t cz = (int64_t)a.y * (int64_t)b.x - (int64_t)a.x * (int64_t)b.y;
    r.x = fx32_from_q32(cx);
    r.y = fx32_from_q32(cy);
    r.z = fx32_from_q32(cz);
    return r;
}

fx32 fx_vec3_len_sq(fx_vec3 v)
{
    return vrx_vec3_dot_wide(v, v);
}

uint32_t fx32_sqrt_floor(uint32_t x, uint32_t *rem)
{
    uint32_t root = 0, left = 0;
    int pairs = 24; /* of bits in x << 16 */

    if (x == 0) {
        *rem = 0;
        return 0;
    }
    while ((x >> 30) == 0) { /* leading zeros add nothing */
        x <<= 2;
        pairs--;
    }
    while (pairs-- > 0) {
        uint32_t trial;

        left = (left << 2) | (x >> 30);
        x <<= 2;
        root <<= 1;
        trial = (root << 1) | 1;
        if (left >= trial) {
            left -= trial;
            root |= 1;
        }
    }
    *rem = left;
    return root;
}

fx32 fx_vec3_len(fx_vec3 v)
{
    fx32 sq = fx_vec3_len_sq(v);
    uint32_t r, rem;

    if (sq <= 0)
        return 0;
    /* Round to nearest: up when sqrt(n) >= r + 0.5, i.e. rem >= r + 1. The
     * result is below 2^24. */
    r = fx32_sqrt_floor((uint32_t)sq, &rem);
    return (fx32)(rem > r ? r + 1 : r);
}

fx32 fx_vec3_normalize(fx_vec3 *v)
{
    fx32 len = fx_vec3_len(*v);
    fx32 inv;
    if (len == 0)
        return 0; /* zero-vector guard: leave v unchanged */
    inv = fx32_div(VRX_ONE, len);
    v->x = fx32_mul(v->x, inv);
    v->y = fx32_mul(v->y, inv);
    v->z = fx32_mul(v->z, inv);
    return len;
}
