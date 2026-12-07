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

/* Integer square root of n < 2^48 (digit-by-digit; exact floor(sqrt)).
 * `bit` walks the powers of four 4^23 .. 1; the caller (fx_vec3_len)
 * guarantees n = len_sq << 16 < 2^48 because len_sq is a Q16.16 fx32. */
static int64_t vrx_isqrt(int64_t n)
{
    int64_t res = 0;
    int64_t bit = (int64_t)1 << 46; /* 4^23; covers n < 2^48 */
    while (bit > n)
        bit >>= 2;
    while (bit != 0) {
        if (n >= res + bit) {
            n -= res + bit;
            res = (res >> 1) + bit;
        } else {
            res >>= 1;
        }
        bit >>= 2;
    }
    return res;
}

fx32 fx_vec3_len(fx_vec3 v)
{
    fx32 sq = fx_vec3_len_sq(v);
    int64_t n, r, rem;
    if (sq <= 0)
        return 0;
    /* sqrt(sq / 2^16) * 2^16 = sqrt(sq * 2^16); compute with round-to-nearest. */
    n = (int64_t)sq << 16;
    r = vrx_isqrt(n);
    rem = n - r * r;
    /* round up when sqrt(n) >= r + 0.5, i.e. rem >= r + 1 (integer form). */
    if (rem >= r + 1)
        r += 1;
    if (r > (int64_t)VRX_INT32_MAX_FX)
        return VRX_INT32_MAX_FX;
    return (fx32)r;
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
