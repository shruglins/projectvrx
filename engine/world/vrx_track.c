/* Track runtime format v1 - generation (S3b-2, D-S3-12..16).
 * See engine/world/vrx_track.h and docs/track_format.md.
 *
 * No heap, no I/O: the generated track is a static singleton (D-S3-16).
 * fx32-only, deterministic; the same segments feed physics, rendering
 * (S3b-3) and future AI (spec section 9).
 */

#include <stddef.h>

#include "world/vrx_track.h"
#include "core/vrx_prof.h"
#include "core/vrx_slow_ram.h"
#include "math/fx_trig.h"
#include "math/fx_vec3.h"
#include "world/vrx_weather.h"

/* Surface grip multipliers (Q16.16), docs/track_format.md section 6.
 * Engine constants - tuning goes through code + tests (D-S3-12). */
const fx32 vrx_surface_friction[VRX_SURFACE_COUNT] = {
    65536, /* dry asphalt  1.00 */
    45875, /* wet asphalt  0.70 */
    29491, /* grass        0.45 */
    36045, /* gravel       0.55 */
    55706, /* kerbs        0.85 */
    45875, /* dirt         0.70 (S5-8, D-S5-23) */
    32768  /* mud          0.50 (Sidewinder, D-SW-3) */
};

/* Static singleton storage (D-S3-16). */
static vrx_track g_track;
static vrx_track_segment g_segments[VRX_TRACK_MAX_SEGMENTS];

/* Values the nearest-segment query needs that depend only on the track:
 * filled once by vrx_track_init (S4-2, D-S4-4). Not part of the runtime
 * format. */
typedef struct vrx_track_derived {
    fx32 length;   /* m, straight line to the next centre */
    fx32 right[2]; /* unit x, z to the road's right (D-S3-17 frame) */
    /* S5-7 ground query (D-S5-20): */
    fx32 grade;    /* height change per horizontal metre to the next centre */
    fx32 dist;     /* m, horizontal distance from segment 0's centre */
    fx32 bank_tan; /* tan(banking): height lost per metre to the right */
    fx32 length_h; /* m, horizontal distance to the next centre */
} vrx_track_derived;
static vrx_track_derived g_derived[VRX_TRACK_MAX_SEGMENTS];
static int g_relief; /* any height, banking or roughness (S5-7) */
static int g_reversed; /* the other way round (D-REV-1) */

/* What the nearest-segment search reads on a flat track, packed into two
 * cache lines of the SH-2 (D-S5-27). x, z only. */
typedef struct vrx_track_flat {
    fx32 center[2];
    fx32 tangent[2];
    fx32 end[2];        /* centre + tangent * length, as rounded there */
    int64_t length_q32; /* from here on the projection is past the end */
} vrx_track_flat;

/* The same with heights, for a track with relief: three cache lines. */
typedef struct vrx_track_hilly {
    fx32 center[3];
    fx32 tangent[3];
    fx32 end[3];
    int64_t length_q32;
} vrx_track_hilly;

/* A track is one or the other (g_relief). */
static union {
    vrx_track_flat flat[VRX_TRACK_MAX_SEGMENTS];
    vrx_track_hilly hilly[VRX_TRACK_MAX_SEGMENTS];
} g_search;
/* The furthest any point of a segment is from its neighbour, in 1/16 m,
 * rounded up: vrx_track_window. */
static uint32_t g_reach;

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
 * direct path is the intended one (D-S3-15); S5-7 takes the signed
 * difference, so negative values (65536 - n) work too (D-S5-20).
 */
static fx_turn vrx_track_lerp_bank(fx_turn a, fx_turn b, uint16_t k)
{
    /* S5-7 (D-S5-20): the signed short way round, so a negative banking
     * (stored as 65536 - n) blends toward 0 through small angles. The old
     * unsigned difference went the long way round; every v1 circuit has
     * banking 0, where both give 0. */
    int32_t diff = (int32_t)(int16_t)(uint16_t)((uint16_t)b - (uint16_t)a);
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

/* Fill g_search from the segments, once g_relief is known. */
static void vrx_track_search_table(uint16_t count)
{
    fx32 length_max = 0, gap_max = 0;
    uint16_t i;
    int k;

    for (i = 0; i < count; i++) {
        const vrx_track_segment *s = &g_segments[i];
        const vrx_track_segment *sn = &g_segments[(i + 1) % count];
        fx32 len = g_derived[i].length, gap;
        fx_vec3 d;

        /* From the end of this segment to the start of the next. */
        d.x = fx32_sub(sn->center[0], fx32_add(s->center[0],
                                               fx32_mul(s->tangent[0], len)));
        d.y = fx32_sub(sn->center[1], fx32_add(s->center[1],
                                               fx32_mul(s->tangent[1], len)));
        d.z = fx32_sub(sn->center[2], fx32_add(s->center[2],
                                               fx32_mul(s->tangent[2], len)));
        gap = fx_vec3_len(d);
        length_max = len > length_max ? len : length_max;
        gap_max = gap > gap_max ? gap : gap_max;
    }
    g_reach = ((uint32_t)length_max >> 12) + ((uint32_t)gap_max >> 12) + 3;

    for (i = 0; i < count; i++) {
        const vrx_track_segment *s = &g_segments[i];
        fx32 len = g_derived[i].length;
        int64_t length_q32 = (int64_t)len * 65536 - 0x8000;

        if (g_relief) {
            vrx_track_hilly *f = &g_search.hilly[i];

            for (k = 0; k < 3; k++) {
                f->center[k] = s->center[k];
                f->tangent[k] = s->tangent[k];
                f->end[k] = fx32_add(s->center[k],
                                     fx32_mul(s->tangent[k], len));
            }
            f->length_q32 = length_q32;
        } else {
            vrx_track_flat *f = &g_search.flat[i];

            for (k = 0; k < 2; k++) {
                f->center[k] = s->center[2 * k];
                f->tangent[k] = s->tangent[2 * k];
                f->end[k] = fx32_add(s->center[2 * k],
                                     fx32_mul(s->tangent[2 * k], len));
            }
            f->length_q32 = length_q32;
        }
    }
}

static void vrx_track_derive(uint16_t count)
{
    static const fx_vec3 y = { VRX_ZERO, VRX_ONE, VRX_ZERO };
    uint16_t i;

    for (i = 0; i < count; i++) {
        const vrx_track_segment *s = &g_segments[i];
        const vrx_track_segment *sn = &g_segments[(i + 1) % count];
        fx_vec3 t = { s->tangent[0], s->tangent[1], s->tangent[2] };
        fx_vec3 c = { s->center[0], s->center[1], s->center[2] };
        fx_vec3 n = { sn->center[0], sn->center[1], sn->center[2] };
        fx_vec3 right = fx_vec3_cross(t, y); /* always horizontal */

        fx_vec3_normalize(&right);
        g_derived[i].length = fx_vec3_len(fx_vec3_sub(n, c));
        g_derived[i].right[0] = right.x;
        g_derived[i].right[1] = right.z;

        /* S5-7 (D-S5-20). Only tracks with relief need these, and only
         * the ground query reads them. */
        {
            fx_vec3 dh = { fx32_sub(n.x, c.x), VRX_ZERO, fx32_sub(n.z, c.z) };
            fx32 len_h = fx_vec3_len(dh);
            fx32 cs = fx_cos(s->banking);

            g_derived[i].grade = len_h > 0
                ? fx32_div(fx32_sub(n.y, c.y), len_h) : VRX_ZERO;
            g_derived[i].dist = i == 0 ? VRX_ZERO
                : fx32_add(g_derived[i - 1].dist,
                           g_derived[i - 1].length_h);
            g_derived[i].length_h = len_h;
            g_derived[i].bank_tan = cs > 0
                ? fx32_div(fx_sin(s->banking), cs) : VRX_ZERO;
            if (s->center[1] != VRX_ZERO || s->banking != 0 ||
                s->roughness != VRX_ZERO) {
                g_relief = 1;
            }
        }
    }
    vrx_track_search_table(count);
}

uint16_t vrx_track_init(const vrx_track_cp *cps, uint16_t cp_count)
{
    return vrx_track_init_ext(cps, NULL, cp_count);
}

/* Barrier distance of control point i: 0 means the default 9 m. */
static fx32 cp_barrier(const vrx_track_cp_ext *ext, uint16_t i)
{
    if (ext == NULL || ext[i].barrier == VRX_ZERO) {
        return VRX_TRACK_BARRIER_MARGIN;
    }
    return ext[i].barrier;
}

static fx32 cp_roughness(const vrx_track_cp_ext *ext, uint16_t i)
{
    return ext == NULL ? VRX_ZERO : ext[i].roughness;
}

uint16_t vrx_track_init_ext(const vrx_track_cp *cps,
                            const vrx_track_cp_ext *ext, uint16_t cp_count)
{
    return vrx_track_init_features(cps, ext, cp_count, NULL, 0);
}

/* Height that feature `f` adds at x = j / length (D-SW-2). */
static fx32 feature_height(const vrx_track_feature *f, uint16_t j)
{
    fx32 x = (fx32)(((uint32_t)j << 16) / f->length); /* 0..1 */
    fx_turn u;

    switch (f->kind) {
    case VRX_FEATURE_JUMP:
        if (x < 49152) { /* 0.75 */
            return fx32_div(fx32_mul(f->height, x), 49152);
        }
        return fx32_div(fx32_mul(f->height, fx32_sub(VRX_ONE, x)), 16384);
    case VRX_FEATURE_WHOOPS:
        u = (fx_turn)(((uint32_t)x * f->count) & 0xFFFFu);
        break;
    default: /* MOUND */
        u = (fx_turn)((uint32_t)x & 0xFFFFu);
        break;
    }
    return fx32_mul(f->height, fx32_sub(VRX_ONE, fx_cos(u))) >> 1;
}

/* Tangent of segment i from its neighbours' centres: the horizontal
 * direction of the spline kept, the grade of the raised centres added. */
static void feature_tangent(uint16_t i, uint16_t count)
{
    vrx_track_segment *s = &g_segments[i];
    const vrx_track_segment *a = &g_segments[(i + count - 1) % count];
    const vrx_track_segment *b = &g_segments[(i + 1) % count];
    fx_vec3 h = { s->tangent[0], VRX_ZERO, s->tangent[2] };
    fx_vec3 d = { fx32_sub(b->center[0], a->center[0]), VRX_ZERO,
                  fx32_sub(b->center[2], a->center[2]) };
    fx32 run = fx_vec3_len(d);

    vrx_track_normalize_safe(&h);
    h.y = run > 0 ? fx32_div(fx32_sub(b->center[1], a->center[1]), run)
                  : VRX_ZERO;
    vrx_track_normalize_safe(&h);
    s->tangent[0] = h.x;
    s->tangent[1] = h.y;
    s->tangent[2] = h.z;
}

int vrx_track_reversed(void)
{
    return g_reversed;
}

/* First segment of f on a lap of `count`: it ends where it started. */
static uint16_t feature_start(const vrx_track_feature *f, uint16_t count,
                              int reversed)
{
    return reversed ? (uint16_t)((2u * count - f->start - f->length) % count)
                    : f->start;
}

uint16_t vrx_track_feature_start(const vrx_track_feature *f)
{
    uint16_t count = g_track.header.segment_count;

    return count > 0 ? feature_start(f, count, g_reversed) : f->start;
}

int vrx_track_forward_segment(int segment)
{
    int count = g_track.header.segment_count;

    if (count == 0) {
        return 0;
    }
    segment %= count;
    segment += segment < 0 ? count : 0;
    return g_reversed && segment > 0 ? count - segment : segment;
}

/* Number the sampled segments the other way round, segment 0 staying the
 * first (D-REV-1). In place: the Saturn has no room for a second copy. */
static void reverse_segments(uint16_t count)
{
    vrx_track_segment *s = g_segments;
    uint16_t last_surface = s[count - 1].surface_type;
    fx32 last_friction = s[count - 1].friction;
    uint16_t i;
    int k;

    /* The surface is that of the road from a segment to the next one. */
    for (i = (uint16_t)(count - 1); i > 0; i--) {
        s[i].surface_type = s[i - 1].surface_type;
        s[i].friction = s[i - 1].friction;
    }
    s[0].surface_type = last_surface;
    s[0].friction = last_friction;
    for (i = 1; i < count - i; i++) {
        vrx_track_segment t = s[i];

        s[i] = s[count - i];
        s[count - i] = t;
    }
    for (i = 0; i < count; i++) {
        for (k = 0; k < 3; k++) {
            s[i].tangent[k] = fx32_sub(VRX_ZERO, s[i].tangent[k]);
        }
        s[i].banking = (fx_turn)(0u - (uint32_t)(uint16_t)s[i].banking);
    }
}

VRX_SLOW_CODE static uint16_t generate(const vrx_track_cp *cps, const vrx_track_cp_ext *ext,
                         uint16_t cp_count, const vrx_track_feature *features,
                         uint16_t feature_count, int reversed)
{
    uint16_t i, k;
    uint16_t seg = 0;

    if (cps == NULL) {
        return 0;
    }
    if (cp_count < 3 || cp_count > VRX_TRACK_MAX_CONTROL_POINTS) {
        return 0;
    }
    if (features == NULL) {
        feature_count = 0;
    }
    for (i = 0; i < feature_count; i++) {
        const vrx_track_feature *f = &features[i];
        uint32_t n = (uint32_t)cp_count * VRX_TRACK_SAMPLES_PER_SPAN;
        if (f->start >= n || f->length < 2 || f->length > n ||
            f->height <= 0 || f->height > (fx32)(8 * 65536) ||
            f->kind >= VRX_FEATURE_KIND_COUNT || f->count == 0) {
            return 0;
        }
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
        if (ext != NULL && (ext[i].roughness < 0 || ext[i].barrier < 0)) {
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
        fx32 r0 = cp_roughness(ext, i), r1 = cp_roughness(ext, ip1);
        fx32 m0b = cp_barrier(ext, i), m1b = cp_barrier(ext, ip1);
        /* Surface is piecewise constant per span (D-S3-15). */
        uint16_t surf = cps[i].surface;
        fx32 fric = vrx_weather_grip(surf); /* D-RAIN-2 */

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
            s->roughness = vrx_track_lerp_fx32(r0, r1, t);
            s->surface_type = surf;
            s->barrier = vrx_track_lerp_fx32(m0b, m1b, t);
            seg++;
        }
    }

    if (reversed) {
        reverse_segments(seg);
    }

    /* Terrain features (D-SW-2): heights first, then the tangents of
     * every segment whose neighbours moved. */
    for (i = 0; i < feature_count; i++) {
        const vrx_track_feature *f = &features[i];
        uint16_t start = feature_start(f, seg, reversed);

        for (k = 1; k < f->length; k++) {
            vrx_track_segment *s = &g_segments[(start + k) % seg];
            s->center[1] = fx32_add(s->center[1], feature_height(f, k));
        }
    }
    for (i = 0; i < feature_count; i++) {
        const vrx_track_feature *f = &features[i];
        uint16_t start = feature_start(f, seg, reversed);

        for (k = 0; k <= f->length; k++) {
            feature_tangent((uint16_t)((start + k) % seg), seg);
        }
    }

    g_reversed = reversed;
    g_relief = 0;
    vrx_track_derive(seg);

    g_track.header.magic = VRX_TRACK_MAGIC;
    g_track.header.version = VRX_TRACK_VERSION;
    g_track.header.segment_count = seg;
    /* Start/finish plus three gates a quarter lap apart (D-S3-39). */
    g_track.header.checkpoint_count = VRX_TRACK_GENERATED_CHECKPOINTS;
    for (i = 0; i < VRX_TRACK_GENERATED_CHECKPOINTS; i++) {
        g_track.checkpoints[i] =
            (uint16_t)((uint32_t)seg * i / VRX_TRACK_GENERATED_CHECKPOINTS);
    }
    return seg;
}

uint16_t vrx_track_init_features(const vrx_track_cp *cps,
                                 const vrx_track_cp_ext *ext,
                                 uint16_t cp_count,
                                 const vrx_track_feature *features,
                                 uint16_t feature_count)
{
    return generate(cps, ext, cp_count, features, feature_count, 0);
}

uint16_t vrx_track_init_reversed(const vrx_track_cp *cps,
                                 const vrx_track_cp_ext *ext,
                                 uint16_t cp_count,
                                 const vrx_track_feature *features,
                                 uint16_t feature_count)
{
    return generate(cps, ext, cp_count, features, feature_count, 1);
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
/* ---- Surface detection (S3b-4, D-S3-14/D-S3-19) ----------------------
 * Stateless windowed nearest-segment query. The caller owns the hint
 * (the sim keeps it in vrx_sim_state, D-S3-20); nothing here is hidden
 * state, so a sim reset cannot leave a stale window behind.
 *
 * Distance ranking uses raw int64 Q32 units (dx*dx + dz*dz of the XZ
 * gap), NOT fx_vec3_len_sq: the latter saturates above ~32768 m^2
 * (S3b-2 note) and would tie-rank distant candidates during a
 * stale-hint scan. The margin (64 m) squares to ~1.76e13 in Q32, far
 * inside int64. */

/* Gap from the slab-clamped closest point on [center[i], center[i+1]]
 * to pos. */
static fx_vec3 vrx_track_gap(const fx32 pos[3], int i)
{
    const vrx_track_segment *s = &g_segments[i];
    fx_vec3 t = { s->tangent[0], s->tangent[1], s->tangent[2] };
    fx_vec3 c = { s->center[0], s->center[1], s->center[2] };
    fx_vec3 p = { pos[0], pos[1], pos[2] };
    fx32 len = g_derived[i].length;
    fx32 sc = fx_vec3_dot(fx_vec3_sub(p, c), t); /* along-track, Q16.16 */
    fx_vec3 closest;

    if (sc < VRX_ZERO) { /* clamp to the slab */
        sc = VRX_ZERO;
    } else if (sc > len) {
        sc = len;
    }
    closest = fx_vec3_add(c, fx_vec3_scale(t, sc));
    return fx_vec3_sub(p, closest);
}

/* Rank one candidate segment: the squared length of vrx_track_gap (int64
 * Q32). |pos| <= 2000 m (format section 2), so each component gap fits
 * int32 Q16.16 and the sum of squares fits int64 without saturation.
 *
 * Most candidates lie wholly ahead of or behind the point; their nearest
 * point is an end of the segment, known since vrx_track_init, and only the
 * one or two beside it need the projection. Same numbers as vrx_track_gap,
 * rounding included (tested).
 *
 * S5-7 (D-S5-20): the height gap counts too, so where one road passes over
 * another a search without a hint picks the road the point is on. */
static inline int64_t vrx_track_rank_hilly(const fx32 pos[3], int i)
{
    const vrx_track_hilly *f = &g_search.hilly[i];
    fx32 x = fx32_sub(pos[0], f->center[0]);
    fx32 y = fx32_sub(pos[1], f->center[1]);
    fx32 z = fx32_sub(pos[2], f->center[2]);
    int64_t along = (int64_t)x * f->tangent[0] + (int64_t)y * f->tangent[1] +
                    (int64_t)z * f->tangent[2];

    if (along >= 0x8000) { /* more than 0 once rounded */
        if (along >= f->length_q32) {
            x = fx32_sub(pos[0], f->end[0]);
            y = fx32_sub(pos[1], f->end[1]);
            z = fx32_sub(pos[2], f->end[2]);
        } else {
            fx32 sc = (fx32)((along + 0x8000) >> 16);

            x = fx32_sub(pos[0], fx32_add(f->center[0],
                                          fx32_mul(f->tangent[0], sc)));
            y = fx32_sub(pos[1], fx32_add(f->center[1],
                                          fx32_mul(f->tangent[1], sc)));
            z = fx32_sub(pos[2], fx32_add(f->center[2],
                                          fx32_mul(f->tangent[2], sc)));
        }
    }
    return (int64_t)x * x + (int64_t)y * y + (int64_t)z * z;
}

/* The same on a flat track (no relief), where every segment has y = 0: the
 * point's height adds the same amount to every distance, so it counts only
 * against the margin. */
static inline int64_t vrx_track_rank_flat(const fx32 pos[3], int i)
{
    const vrx_track_flat *f = &g_search.flat[i];
    fx32 x = fx32_sub(pos[0], f->center[0]);
    fx32 z = fx32_sub(pos[2], f->center[1]);
    int64_t along = (int64_t)x * f->tangent[0] + (int64_t)z * f->tangent[1];

    if (along >= 0x8000) { /* more than 0 once rounded */
        if (along >= f->length_q32) {
            x = fx32_sub(pos[0], f->end[0]);
            z = fx32_sub(pos[2], f->end[1]);
        } else {
            fx32 sc = (fx32)((along + 0x8000) >> 16);

            x = fx32_sub(pos[0], fx32_add(f->center[0],
                                          fx32_mul(f->tangent[0], sc)));
            z = fx32_sub(pos[2], fx32_add(f->center[1],
                                          fx32_mul(f->tangent[1], sc)));
        }
    }
    return (int64_t)x * x + (int64_t)z * z;
}

/* Signed lateral offset from segment i in the mesh-builder frame (D-S3-17):
 * right = tangent x +Y (left-handed cross; +X for a +Z tangent), so the
 * physics query and the rendered edges cannot disagree. */
static fx32 vrx_track_lateral(const fx32 pos[3], int i)
{
    fx_vec3 right = { g_derived[i].right[0], VRX_ZERO, g_derived[i].right[1] };
    return fx_vec3_dot(vrx_track_gap(pos, i), right);
}

static inline int64_t vrx_track_rank(const fx32 pos[3], int i)
{
    return g_relief ? vrx_track_rank_hilly(pos, i)
                    : vrx_track_rank_flat(pos, i);
}

/* Square root of a distance in 1/256 m^2 -> 1/16 m, rounded up, plus one
 * for the rounding of the distances themselves. n < 2^28. */
static uint32_t vrx_track_root(uint32_t n)
{
    uint32_t res = 0, bit = (uint32_t)1 << 26;

    while (bit > n) {
        bit >>= 2;
    }
    while (bit != 0) {
        if (n >= res + bit) {
            n -= res + bit;
            res = (res >> 1) + bit;
        } else {
            res >>= 1;
        }
        bit >>= 2;
    }
    return res + 2;
}

/* The nearest of the segments hint - window .. hint + window, the first of
 * them in that order when two are equally near; *rank gets its distance.
 *
 * Without looking at all of them (D-S5-29): a segment is never nearer than
 * its neighbour by more than g_reach. So from the ends of the window
 * inwards, a segment much further away than the best so far rules out the
 * next ones too. The hint comes first: it is nearly always the nearest. */
static int vrx_track_window(const fx32 pos[3], int hint, int window,
                            int count, int64_t *rank)
{
    const int64_t limit = (int64_t)1 << 52; /* 1 km, what the root takes */
    int64_t best_d2 = vrx_track_rank(pos, hint);
    int best = 0, side; /* from the hint */
    uint32_t root = 0;  /* of best_d2; 0 = not worked out */

    for (side = -1; side <= 1; side += 2) {
        int k = window;

        while (k > 0) {
            int off = side * k, idx = hint + off;
            int64_t d2;

            idx = idx < 0 ? idx + count : idx >= count ? idx - count : idx;
            d2 = vrx_track_rank(pos, idx);
            k--;
            if (d2 < best_d2 || (d2 == best_d2 && off < best)) {
                best = off;
                best_d2 = d2;
                root = 0;
            } else if (k > 0 && d2 < limit) {
                uint32_t far = (uint32_t)(d2 >> 24), t;

                if (root == 0) {
                    root = vrx_track_root((uint32_t)(best_d2 >> 24));
                }
                for (t = root + g_reach; k > 0 && far > t * t; t += g_reach) {
                    k--;
                }
            }
        }
    }
    *rank = best_d2;
    best += hint;
    return best < 0 ? best + count : best >= count ? best - count : best;
}

/* Nearest segment to pos: windowed around hint (+- window, loop-wrapped,
 * ascending index order -> deterministic tie-break), full rescan when the
 * windowed best is farther than the margin or there is no hint. hint must
 * be < count; count > 0. */
static int vrx_track_search(const fx32 pos[3], int hint, int window,
                            uint16_t count)
{
    int i, best = -1;
    int64_t best_d2 = 0;
    const int64_t height2 = g_relief ? 0 : (int64_t)pos[1] * pos[1];
    /* 64 m margin squared, Q32 units (D-S3-19). */
    const int64_t margin_d2 =
        (int64_t)VRX_TRACK_DETECT_MARGIN * (int64_t)VRX_TRACK_DETECT_MARGIN;

    /* Pass 1: window around the hint. A track too small to window goes
     * straight to the full scan. */
    if (hint >= 0 && hint < (int)count && count > 2 * window) {
        best = vrx_track_window(pos, hint, window, count, &best_d2);
        if (best_d2 + height2 <= margin_d2) {
            return best; /* windowed hit - the common case */
        }
    }

    /* Pass 2: stale hint (or no hint) - full rescan, global best. */
    best = -1;
    for (i = 0; i < (int)count; i++) {
        int64_t d2 = vrx_track_rank(pos, i);

        if (best < 0 || d2 < best_d2) {
            best = i;
            best_d2 = d2;
        }
    }
    return best;
}

static int vrx_track_nearest(const fx32 pos[3], int hint, int window,
                             uint16_t count)
{
    int prof = vrx_prof_enter(VRX_PROF_SEARCH);
    int best = vrx_track_search(pos, hint, window, count);

    vrx_prof_leave(prof);
    return best;
}

int vrx_track_detect(const fx32 pos[3], int hint, vrx_track_hit *out)
{
    const vrx_track *trk = vrx_track_get();
    const vrx_track_segment *segs;
    uint16_t count;
    int best;

    if (trk == NULL || pos == NULL || out == NULL) {
        return 0;
    }
    segs = vrx_track_segments();
    if (segs == NULL) {
        return 0;
    }
    count = trk->header.segment_count;
    if (count == 0) {
        return 0;
    }
    /* Out-of-range hints are a caller bug (D-S3-19): reject. Negative
     * hints mean "no hint" = full scan. */
    if (hint >= (int)count) {
        return 0;
    }
    best = vrx_track_nearest(pos, hint, VRX_TRACK_DETECT_WINDOW, count);
    {
        const vrx_track_segment *s = &segs[best];
        fx32 half = s->width >> 1; /* exact in fx32 */
        fx32 best_lat = vrx_track_lateral(pos, best);
        fx32 lat_abs = (best_lat < VRX_ZERO) ? fx32_sub(VRX_ZERO, best_lat)
                                             : best_lat;
        uint16_t surf;

        out->segment = (uint16_t)best;
        out->lateral_offset = best_lat;
        if (lat_abs <= half) {
            surf = s->surface_type;      /* on road (D-S3-14) */
        } else {
            surf = VRX_SURFACE_GRASS;    /* off road until shoulders */
        }
        out->surface_type = surf;
        out->friction = vrx_weather_grip(surf);
        return 1;
    }
}

/* ---- Outer boundary (S3b-5, D-S3-34) -------------------------------- */

/* Rounded-down sqrt of a Q32 squared distance -> Q16.16. In int64 because
 * fx_vec3_len saturates above ~181 m and a car may be placed anywhere. */
static fx32 vrx_track_sqrt_q32(int64_t n)
{
    int64_t res = 0;
    int64_t bit = (int64_t)1 << 60;

    while (bit > n) {
        bit >>= 2;
    }
    while (bit != 0) {
        if (n >= res + bit) {
            n -= res + bit;
            res = (res >> 1) + bit;
        } else {
            res >>= 1;
        }
        bit >>= 2;
    }
    return fx32_clamp_int64(res);
}

int vrx_track_barrier(const fx32 pos[3], int hint,
                      vrx_track_barrier_hit *out)
{
    const vrx_track_segment *segs = vrx_track_segments();
    vrx_track_hit hit;
    fx_vec3 q;

    if (out == NULL || !vrx_track_detect(pos, hint, &hit)) {
        return 0;
    }
    q = vrx_track_gap(pos, hit.segment);
    out->segment = hit.segment;
    out->distance = vrx_track_sqrt_q32((int64_t)q.x * q.x +
                                       (int64_t)q.z * q.z);
    out->penetration = fx32_sub(out->distance,
        fx32_add(segs[hit.segment].width >> 1, segs[hit.segment].barrier));
    out->normal[0] = out->normal[1] = VRX_ZERO;
    if (out->distance > VRX_ZERO) {
        out->normal[0] = fx32_div(q.x, out->distance);
        out->normal[1] = fx32_div(q.z, out->distance);
    }
    return 1;
}

/* ---- Ground under a point (S5-7, D-S5-20/21) ------------------------ */

/* Window for the ground query: the point is a wheel, within 1.4 m of the
 * car's centre, and segments are about 2-3 m long. */
#define VRX_TRACK_GROUND_WINDOW 2

int vrx_track_has_relief(void)
{
    return vrx_track_get() != NULL && g_relief;
}

/* 2 pi / wavelength, rad per m: the slope of a ripple of unit height. */
static fx32 wave_k(fx32 wavelength)
{
    return fx32_div(VRX_2PI, wavelength);
}

int vrx_track_ground_at(const fx32 pos[3], int hint, vrx_track_ground *out)
{
    const vrx_track *trk = vrx_track_get();
    const vrx_track_segment *s;
    const vrx_track_derived *d;
    uint16_t count;
    int best;
    fx32 fwd[2], dx, dz, a, l, half, h, da, dl;

    if (out == NULL) {
        return 0;
    }
    out->height = VRX_ZERO;
    out->slope[0] = out->slope[1] = VRX_ZERO;
    out->segment = 0;
    if (trk == NULL || pos == NULL) {
        return 0;
    }
    count = trk->header.segment_count;
    if (count == 0 || hint >= (int)count) {
        return 0;
    }
    if (!g_relief) {
        /* Flat circuit: the old ground plane at y = 0, no search. */
        out->segment = (uint16_t)(hint < 0 ? 0 : hint);
        return 1;
    }
    best = vrx_track_nearest(pos, hint, VRX_TRACK_GROUND_WINDOW, count);
    s = &g_segments[best];
    d = &g_derived[best];
    out->segment = (uint16_t)best;

    /* Horizontal frame of the segment: forward and right. */
    fwd[0] = fx32_sub(VRX_ZERO, d->right[1]);
    fwd[1] = d->right[0];
    dx = fx32_sub(pos[0], s->center[0]);
    dz = fx32_sub(pos[2], s->center[2]);
    a = fx32_add(fx32_mul(dx, fwd[0]), fx32_mul(dz, fwd[1]));
    l = fx32_add(fx32_mul(dx, d->right[0]), fx32_mul(dz, d->right[1]));
    half = s->width >> 1;

    /* Centre height, linear to the next centre; the banking tilts the
     * road (+ banking raises the left edge, format section 5). Beyond the
     * edge the ground stays at the edge height out to the barrier. */
    h = fx32_add(s->center[1], fx32_mul(d->grade, a));
    da = d->grade;
    if (l > half) {
        h = fx32_sub(h, fx32_mul(half, d->bank_tan));
        dl = VRX_ZERO;
    } else if (l < -half) {
        h = fx32_add(h, fx32_mul(half, d->bank_tan));
        dl = VRX_ZERO;
    } else {
        h = fx32_sub(h, fx32_mul(l, d->bank_tan));
        dl = fx32_sub(VRX_ZERO, d->bank_tan);
    }

    /* Bumps on the road (D-S5-21): 0.6 * sin(along) * cos(across) +
     * 0.4 * sin(diagonal), times the roughness. The low 16 bits of
     * distance / wavelength are the phase in turn units. */
    if (s->roughness > VRX_ZERO && l <= half && l >= -half) {
        fx32 r = s->roughness;
        fx32 along = fx32_add(d->dist, a);
        fx_turn pa = (fx_turn)(fx32_div(along, VRX_TRACK_BUMP_WAVE_A) & 0xFFFF);
        fx_turn pl = (fx_turn)(fx32_div(l, VRX_TRACK_BUMP_WAVE_LAT) & 0xFFFF);
        fx_turn pb = (fx_turn)((fx32_div(along, VRX_TRACK_BUMP_WAVE_B) +
                                fx32_div(l, VRX_TRACK_BUMP_WAVE_DIAG)) &
                               0xFFFF);
        fx32 sa = fx_sin(pa), ca = fx_cos(pa);
        fx32 sl = fx_sin(pl), cl = fx_cos(pl);
        fx32 sb = fx_sin(pb), cb = fx_cos(pb);
        fx32 r6 = fx32_mul(r, 39322); /* 0.6 r */
        fx32 r4 = fx32_mul(r, 26214); /* 0.4 r */

        h = fx32_add(h, fx32_add(fx32_mul(r6, fx32_mul(sa, cl)),
                                 fx32_mul(r4, sb)));
        da = fx32_add(da, fx32_add(
            fx32_mul(fx32_mul(r6, wave_k(VRX_TRACK_BUMP_WAVE_A)),
                     fx32_mul(ca, cl)),
            fx32_mul(fx32_mul(r4, wave_k(VRX_TRACK_BUMP_WAVE_B)), cb)));
        dl = fx32_add(dl, fx32_sub(
            fx32_mul(fx32_mul(r4, wave_k(VRX_TRACK_BUMP_WAVE_DIAG)), cb),
            fx32_mul(fx32_mul(r6, wave_k(VRX_TRACK_BUMP_WAVE_LAT)),
                     fx32_mul(sa, sl))));
    }

    out->height = h;
    out->slope[0] = fx32_add(fx32_mul(da, fwd[0]), fx32_mul(dl, d->right[0]));
    out->slope[1] = fx32_add(fx32_mul(da, fwd[1]), fx32_mul(dl, d->right[1]));
    return 1;
}
