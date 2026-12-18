/* Track runtime format v1 - generation (S3b-2, D-S3-12..16).
 * See engine/world/vrx_track.h and docs/track_format.md.
 *
 * No heap, no I/O: the generated track is a static singleton (D-S3-16).
 * fx32-only, deterministic; the same segments feed physics, rendering
 * (S3b-3) and future AI (spec section 9).
 */

#include <stddef.h>

#include "world/vrx_track.h"
#include "math/fx_vec3.h"

/* Surface grip multipliers (Q16.16), docs/track_format.md section 6.
 * Engine constants - tuning goes through code + tests (D-S3-12). */
const fx32 vrx_surface_friction[VRX_SURFACE_COUNT] = {
    65536, /* dry asphalt  1.00 */
    45875, /* wet asphalt  0.70 */
    29491, /* grass        0.45 */
    36045, /* gravel       0.55 */
    55706  /* kerbs        0.85 */
};

/* Static singleton storage (D-S3-16). */
static vrx_track g_track;
static vrx_track_segment g_segments[VRX_TRACK_MAX_SEGMENTS];

/* +-2000 m position limit (format section 2) in Q16.16 units. */
#define VRX_TRACK_MAX_POS_UNITS ((fx32)(2000 * 65536))

/* Integer fx32 constants used by the Hermite basis below. */
#define VRX_FX2 ((fx32)(2 * 65536))
#define VRX_FX3 ((fx32)(3 * 65536))
#define VRX_FX4 ((fx32)(4 * 65536))
#define VRX_FX6 ((fx32)(6 * 65536))

static fx_vec3 vrx_track_cp_vec(const vrx_track_cp *cp)
{
    fx_vec3 v;
    v.x = cp->pos[0];
    v.y = cp->pos[1];
    v.z = cp->pos[2];
    return v;
}

/* Linear interpolation in fx32: a + (b - a) * t, rounding per fx32 op. */
static fx32 vrx_track_lerp_fx32(fx32 a, fx32 b, fx32 t)
{
    return fx32_add(a, fx32_mul(fx32_sub(b, a), t));
}

/* Linear banking interpolation in turn units: a + round((b - a) * k /
 * 16), wrapping at 2^16, round-to-nearest ties away from zero. Banking
 * values are authored small (|banking| far below 0.5 turn), so the
 * direct path is the intended one - no shortest-arc handling (D-S3-15).
 */
static fx_turn vrx_track_lerp_bank(fx_turn a, fx_turn b, uint16_t k)
{
    int32_t diff = (int32_t)(uint16_t)b - (int32_t)(uint16_t)a;
    int32_t prod = diff * (int32_t)k;
    int32_t mag = prod < 0 ? -prod : prod;
    int32_t off = (mag + 8) / 16; /* round to nearest, ties away from zero */
    int32_t res = (int32_t)(uint16_t)a + (prod < 0 ? -off : off);
    return (fx_turn)(uint16_t)res;
}

/* Hermite blend: h00*a + h10*b + h01*ma + h11*mb. */
static fx32 vrx_track_mix4(fx32 h00, fx32 h10, fx32 h01, fx32 h11,
                           fx32 a, fx32 b, fx32 ma, fx32 mb)
{
    return fx32_add(fx32_add(fx32_mul(h00, a), fx32_mul(h10, b)),
                    fx32_add(fx32_mul(h01, ma), fx32_mul(h11, mb)));
}

/* Normalise a spline derivative vector. fx_vec3_len_sq saturates above
 * ~32768 m^2, which sharp-cornered spline derivatives can exceed (the
 * provisional triangle circuit reaches ~275 m/s samples). Normalisation
 * is scale-invariant, so right-shift (exact power-of-two scaling) until
 * the squared length is back in fx32 range, then normalise. */
static void vrx_track_normalize_safe(fx_vec3 *v)
{
    while (fx_vec3_len_sq(*v) == VRX_INT32_MAX_FX) {
        v->x >>= 1;
        v->y >>= 1;
        v->z >>= 1;
    }
    fx_vec3_normalize(v);
}

uint16_t vrx_track_init(const vrx_track_cp *cps, uint16_t cp_count)
{
    uint16_t i, k;
    uint16_t seg = 0;

    if (cps == NULL) {
        return 0;
    }
    if (cp_count < 3 || cp_count > VRX_TRACK_MAX_CONTROL_POINTS) {
        return 0;
    }

    /* Field validation (format section 2 + D-S3-16). */
    for (i = 0; i < cp_count; i++) {
        int axis;
        for (axis = 0; axis < 3; axis++) {
            fx32 p = cps[i].pos[axis];
            if (p > VRX_TRACK_MAX_POS_UNITS || p < -VRX_TRACK_MAX_POS_UNITS) {
                return 0; /* outside +-2000 m */
            }
        }
        if (cps[i].width <= 0) {
            return 0;
        }
        if (cps[i].surface >= VRX_SURFACE_COUNT) {
            return 0;
        }
    }
    /* No duplicate consecutive points; the loop wraps (last, first). */
    for (i = 0; i < cp_count; i++) {
        const vrx_track_cp *a = &cps[i];
        const vrx_track_cp *b = &cps[(i + 1) % cp_count];
        if (a->pos[0] == b->pos[0] && a->pos[1] == b->pos[1] &&
            a->pos[2] == b->pos[2]) {
            return 0;
        }
    }

    /* Uniform closed Catmull-Rom sampling (D-S3-13, D-S3-15). Span i
     * runs p[i] -> p[i+1] with control-point tangents
     * m[j] = (p[j+1] - p[j-1]) / 2 (indices wrap); sample k of the span
     * sits at t = k/16. */
    for (i = 0; i < cp_count; i++) {
        uint16_t im1 = (i == 0) ? (uint16_t)(cp_count - 1) : (uint16_t)(i - 1);
        uint16_t ip1 = (uint16_t)((i + 1) % cp_count);
        uint16_t ip2 = (uint16_t)((i + 2) % cp_count);

        fx_vec3 p0 = vrx_track_cp_vec(&cps[i]);
        fx_vec3 p1 = vrx_track_cp_vec(&cps[ip1]);
        fx_vec3 m0 = fx_vec3_scale(
            fx_vec3_sub(vrx_track_cp_vec(&cps[ip1]), vrx_track_cp_vec(&cps[im1])),
            VRX_HALF);
        fx_vec3 m1 = fx_vec3_scale(
            fx_vec3_sub(vrx_track_cp_vec(&cps[ip2]), p0),
            VRX_HALF);
        fx32 w0 = cps[i].width;
        fx32 w1 = cps[ip1].width;
        fx_turn b0 = cps[i].banking;
        fx_turn b1 = cps[ip1].banking;
        /* Surface is piecewise constant per span (D-S3-15). */
        uint16_t surf = cps[i].surface;
        fx32 fric = vrx_surface_friction[surf];

        for (k = 0; k < VRX_TRACK_SAMPLES_PER_SPAN; k++) {
            fx32 t = (fx32)((uint32_t)k * (65536u / VRX_TRACK_SAMPLES_PER_SPAN));
            fx32 t2 = fx32_mul(t, t);
            fx32 t3 = fx32_mul(t2, t);

            /* Cubic Hermite basis values. */
            fx32 h00 = fx32_add(fx32_sub(fx32_mul(VRX_FX2, t3),
                                         fx32_mul(VRX_FX3, t2)),
                                VRX_ONE);
            fx32 h10 = fx32_sub(fx32_mul(VRX_FX3, t2), fx32_mul(VRX_FX2, t3));
            fx32 h01 = fx32_add(fx32_sub(t3, fx32_mul(VRX_FX2, t2)), t);
            fx32 h11 = fx32_sub(t3, t2);

            /* Basis derivatives. */
            fx32 d00 = fx32_sub(fx32_mul(VRX_FX6, t2), fx32_mul(VRX_FX6, t));
            fx32 d10 = fx32_sub(fx32_mul(VRX_FX6, t), fx32_mul(VRX_FX6, t2));
            fx32 d01 = fx32_add(fx32_sub(fx32_mul(VRX_FX3, t2),
                                         fx32_mul(VRX_FX4, t)),
                                VRX_ONE);
            fx32 d11 = fx32_sub(fx32_mul(VRX_FX3, t2), fx32_mul(VRX_FX2, t));

            fx_vec3 c, d;
            c.x = vrx_track_mix4(h00, h10, h01, h11, p0.x, p1.x, m0.x, m1.x);
            c.y = vrx_track_mix4(h00, h10, h01, h11, p0.y, p1.y, m0.y, m1.y);
            c.z = vrx_track_mix4(h00, h10, h01, h11, p0.z, p1.z, m0.z, m1.z);
            d.x = vrx_track_mix4(d00, d10, d01, d11, p0.x, p1.x, m0.x, m1.x);
            d.y = vrx_track_mix4(d00, d10, d01, d11, p0.y, p1.y, m0.y, m1.y);
            d.z = vrx_track_mix4(d00, d10, d01, d11, p0.z, p1.z, m0.z, m1.z);
            vrx_track_normalize_safe(&d);

            vrx_track_segment *s = &g_segments[seg];
            s->center[0] = c.x;
            s->center[1] = c.y;
            s->center[2] = c.z;
            s->tangent[0] = d.x;
            s->tangent[1] = d.y;
            s->tangent[2] = d.z;
            s->width = vrx_track_lerp_fx32(w0, w1, t);
            s->banking = vrx_track_lerp_bank(b0, b1, k);
            s->elevation = 0; /* v1 flat (format section 3.2) */
            s->friction = fric;
            s->roughness = 0; /* reserved, v1 (format section 3.2) */
            s->surface_type = surf;
            seg++;
        }
    }

    g_track.header.magic = VRX_TRACK_MAGIC;
    g_track.header.version = VRX_TRACK_VERSION;
    g_track.header.segment_count = seg;
    g_track.header.checkpoint_count = 1; /* start/finish only in v1 (D-S3-16) */
    g_track.checkpoints[0] = 0;
    return seg;
}

const vrx_track *vrx_track_get(void)
{
    /* magic is set only by a successful vrx_track_init. */
    if (g_track.header.magic != VRX_TRACK_MAGIC) {
        return NULL;
    }
    return &g_track;
}

const vrx_track_segment *vrx_track_segments(void)
{
    if (vrx_track_get() == NULL) {
        return NULL;
    }
    return g_segments;
}