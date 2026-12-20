/* Racing and overtaking lines (S5-2, D-S5-15). See vrx_line.h. */

#include "ai/vrx_line.h"

#include <stddef.h>

#include "math/fx_trig.h"
#include "math/fx_vec3.h"
#include "world/vrx_track.h"

static fx32 g_offset[VRX_LINE_COUNT][VRX_TRACK_MAX_SEGMENTS];
static fx32 g_speed[VRX_LINE_COUNT][VRX_TRACK_MAX_SEGMENTS];
static fx32 g_right[VRX_TRACK_MAX_SEGMENTS][2];
static fx32 g_limit[VRX_TRACK_MAX_SEGMENTS]; /* largest |offset| */
static fx32 g_work[VRX_TRACK_MAX_SEGMENTS];
static uint16_t g_count;
static fx32 g_seg_len;

static int wrap(int i, int n)
{
    i %= n;
    return i < 0 ? i + n : i;
}

fx32 vrx_line_sqrt(fx32 x)
{
    /* sqrt(x / 65536) * 65536 = sqrt(x * 65536); bit-by-bit, exact floor. */
    uint64_t v, r = 0, bit = (uint64_t)1 << 62;

    if (x <= 0) {
        return 0;
    }
    v = (uint64_t)x << 16;
    while (bit > v) {
        bit >>= 2;
    }
    while (bit != 0) {
        if (v >= r + bit) {
            v -= r + bit;
            r = (r >> 1) + bit;
        } else {
            r >>= 1;
        }
        bit >>= 2;
    }
    return (fx32)r;
}

static fx32 clamp(fx32 x, fx32 lim)
{
    return x > lim ? lim : x < -lim ? -lim : x;
}

static void point(int line, int i, fx32 out[2])
{
    const vrx_track_segment *s = &vrx_track_segments()[i];
    fx32 o = g_offset[line][i];

    out[0] = fx32_add(s->center[0], fx32_mul(g_right[i][0], o));
    out[1] = fx32_add(s->center[2], fx32_mul(g_right[i][1], o));
}

static fx32 dist(const fx32 a[2], const fx32 b[2])
{
    fx_vec3 d = { fx32_sub(b[0], a[0]), VRX_ZERO, fx32_sub(b[1], a[1]) };
    return fx_vec3_len(d);
}

/* Running average of offsets over +-half segments, `passes` times, round
 * the loop; clamped to the road afterwards. */
static void average(fx32 *o, int n, int half, int passes)
{
    int pass, i, k, w = 2 * half + 1;

    for (pass = 0; pass < passes; pass++) {
        int64_t sum = 0;

        for (k = -half; k <= half; k++) {
            sum += o[wrap(k, n)];
        }
        for (i = 0; i < n; i++) {
            g_work[i] = (fx32)(sum / w);
            sum += o[wrap(i + half + 1, n)];
            sum -= o[wrap(i - half, n)];
        }
        for (i = 0; i < n; i++) {
            o[i] = clamp(g_work[i], g_limit[i]);
        }
    }
}

/* Minimum-curvature smoothing on every VRX_LINE_COARSE-th segment, then
 * linear interpolation in between. */
static void racing_line(int n)
{
    const vrx_track_segment *segs = vrx_track_segments();
    int m = n / VRX_LINE_COARSE, sweep, j, i;
    fx32 *o = g_work; /* coarse offsets */

    for (j = 0; j < m; j++) {
        o[j] = VRX_ZERO;
    }
    for (sweep = 0; sweep < VRX_LINE_SWEEPS; sweep++) {
        for (j = 0; j < m; j++) {
            /* Least squared curvature: the point that minimises the second
             * differences around it, P = (4 (P-1 + P+1) - (P-2 + P+2)) / 6,
             * projected on this segment's sideways axis. Relative to this
             * centre so the sums stay small. */
            static const int8_t w[4] = { -1, 4, 4, -1 };
            static const int8_t d[4] = { -2, -1, 1, 2 };
            int c = j * VRX_LINE_COARSE, k;
            fx32 mx = 0, mz = 0;

            for (k = 0; k < 4; k++) {
                int jj = wrap(j + d[k], m), s = jj * VRX_LINE_COARSE;
                fx32 px = fx32_add(segs[s].center[0] - segs[c].center[0],
                                   fx32_mul(g_right[s][0], o[jj]));
                fx32 pz = fx32_add(segs[s].center[2] - segs[c].center[2],
                                   fx32_mul(g_right[s][1], o[jj]));

                mx += px * w[k];
                mz += pz * w[k];
            }
            mx /= 6;
            mz /= 6;
            o[j] = clamp(fx32_add(fx32_mul(mx, g_right[c][0]),
                                  fx32_mul(mz, g_right[c][1])),
                         g_limit[c]);
        }
    }
    for (i = 0; i < n; i++) {
        int j0 = i / VRX_LINE_COARSE, k = i % VRX_LINE_COARSE;
        fx32 a = o[j0], b = o[wrap(j0 + 1, m)];

        g_offset[VRX_LINE_RACING][i] =
            clamp(a + (b - a) * k / VRX_LINE_COARSE, g_limit[i]);
    }
    /* Round off the corners the interpolation leaves every few segments. */
    average(g_offset[VRX_LINE_RACING], n, VRX_LINE_COARSE, 2);
}

/* Racing line moved toward the side with more room, then a running
 * average (twice) so the side changes gradually. */
static void overtake_line(int n)
{
    fx32 *o = g_offset[VRX_LINE_OVERTAKE];
    int i;

    for (i = 0; i < n; i++) {
        fx32 r = g_offset[VRX_LINE_RACING][i];
        o[i] = clamp(r > 0 ? r - VRX_LINE_SHIFT : r + VRX_LINE_SHIFT,
                     g_limit[i]);
    }
    average(o, n, VRX_LINE_AVERAGE, 2);
}

/* Target speeds of one line from its own curvature, then braking. */
static void speeds(int line, int n)
{
    fx32 *v = g_speed[line];
    const vrx_track_segment *segs = vrx_track_segments();
    int i, lap;

    for (i = 0; i < n; i++) {
        fx32 a[2], b[2], p[2], q[2];
        fx_turn ha, hb;
        int dh;
        int64_t num, den;

        /* Heading change over 2 * VRX_LINE_SPAN segments, centred on i:
         * the mean curvature of about 15 m of line. */
        point(line, wrap(i - VRX_LINE_SPAN, n), a);
        point(line, wrap(i - VRX_LINE_SPAN + 1, n), b);
        ha = fx_atan2(fx32_sub(b[0], a[0]), fx32_sub(b[1], a[1]));
        point(line, wrap(i + VRX_LINE_SPAN - 1, n), p);
        point(line, wrap(i + VRX_LINE_SPAN, n), q);
        hb = fx_atan2(fx32_sub(q[0], p[0]), fx32_sub(q[1], p[1]));
        dh = (int16_t)(hb - ha);
        dh = dh < 0 ? -dh : dh;
        /* v^2 = a_lat * R = a_lat * ds / dtheta, dtheta = dh * 2pi / 65536
         * rad, ds ~ the distance from a to q. */
        /* S5-8 (D-S5-23): scaled by the road's grip, exactly 1 on dry
         * asphalt. */
        num = (int64_t)fx32_mul(VRX_LINE_A_LAT, segs[i].friction) *
              dist(a, q); /* Q32 */
        den = (int64_t)dh * VRX_2PI;                /* Q16 * 2^16 = Q32 */
        if (den == 0 ||
            num >= (int64_t)fx32_mul(VRX_LINE_V_TOP, VRX_LINE_V_TOP) * den /
                       65536) {
            v[i] = VRX_LINE_V_TOP;
        } else {
            v[i] = vrx_line_sqrt((fx32)(num * 65536 / den));
        }
    }
    /* The tightest bit nearby sets the speed: minimum over +-SPAN. */
    for (i = 0; i < n; i++) {
        int k;
        fx32 lo = v[i];

        for (k = -VRX_LINE_SPAN; k <= VRX_LINE_SPAN; k++) {
            fx32 x = v[wrap(i + k, n)];
            lo = x < lo ? x : lo;
        }
        g_work[i] = lo;
    }
    for (i = 0; i < n; i++) {
        v[i] = g_work[i];
    }
    /* Braking: v_i <= sqrt(v_next^2 + 2 a ds), backwards, twice round. */
    for (lap = 0; lap < 2; lap++) {
        for (i = n - 1; i >= 0; i--) {
            fx32 a[2], b[2], lim;
            int j = wrap(i + 1, n);

            point(line, i, a);
            point(line, j, b);
            lim = vrx_line_sqrt(fx32_add(
                fx32_mul(v[j], v[j]),
                fx32_mul(2 * fx32_mul(VRX_LINE_A_BRAKE, segs[i].friction),
                         dist(a, b))));
            if (v[i] > lim) {
                v[i] = lim;
            }
        }
    }
}

uint16_t vrx_line_init(void)
{
    const vrx_track *trk = vrx_track_get();
    const vrx_track_segment *segs = vrx_track_segments();
    int n, i;

    g_count = 0;
    if (trk == NULL || segs == NULL) {
        return 0;
    }
    n = trk->header.segment_count;
    for (i = 0; i < n; i++) {
        fx_vec3 r = { segs[i].tangent[2], VRX_ZERO,
                      fx32_sub(VRX_ZERO, segs[i].tangent[0]) };
        fx32 lim = fx32_sub(segs[i].width / 2, VRX_LINE_EDGE);

        fx_vec3_normalize(&r);
        g_right[i][0] = r.x;
        g_right[i][1] = r.z;
        g_limit[i] = lim > 0 ? lim : 0;
    }
    {
        int64_t lap = 0;

        for (i = 0; i < n; i++) {
            const fx32 *a = segs[i].center, *b = segs[wrap(i + 1, n)].center;
            fx_vec3 d = { fx32_sub(b[0], a[0]), VRX_ZERO,
                          fx32_sub(b[2], a[2]) };
            lap += fx_vec3_len(d);
        }
        g_seg_len = (fx32)(lap / n);
    }
    racing_line(n);
    overtake_line(n);
    speeds(VRX_LINE_RACING, n);
    speeds(VRX_LINE_OVERTAKE, n);
    g_count = (uint16_t)n;
    return g_count;
}

fx32 vrx_line_segment_length(void)
{
    return g_count != 0 ? g_seg_len : 0;
}

uint16_t vrx_line_count(void)
{
    return g_count;
}

fx32 vrx_line_offset(int line, int seg)
{
    if (g_count == 0 || line < 0 || line >= VRX_LINE_COUNT) {
        return 0;
    }
    return g_offset[line][wrap(seg, g_count)];
}

fx32 vrx_line_speed(int line, int seg)
{
    if (g_count == 0 || line < 0 || line >= VRX_LINE_COUNT) {
        return 0;
    }
    return g_speed[line][wrap(seg, g_count)];
}

void vrx_line_right(int seg, fx32 out[2])
{
    out[0] = out[1] = 0;
    if (g_count != 0) {
        seg = wrap(seg, g_count);
        out[0] = g_right[seg][0];
        out[1] = g_right[seg][1];
    }
}

void vrx_line_point(int seg, fx32 blend, fx32 out[2])
{
    const vrx_track_segment *s;
    fx32 a, b, o;

    out[0] = out[1] = 0;
    if (g_count == 0) {
        return;
    }
    seg = wrap(seg, g_count);
    s = &vrx_track_segments()[seg];
    a = g_offset[VRX_LINE_RACING][seg];
    b = g_offset[VRX_LINE_OVERTAKE][seg];
    o = fx32_add(a, fx32_mul(fx32_sub(b, a), blend));
    out[0] = fx32_add(s->center[0], fx32_mul(g_right[seg][0], o));
    out[1] = fx32_add(s->center[2], fx32_mul(g_right[seg][1], o));
}
