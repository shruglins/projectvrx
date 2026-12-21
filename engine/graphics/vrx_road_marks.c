/* Road marks (D-MARK-1). See vrx_road_marks.h. Fixed point only: the
 * Saturn builds this file too. */

#include "graphics/vrx_road_marks.h"

#include <stddef.h>

#include "graphics/vrx_palette.h"
#include "world/vrx_track.h"

#define FXM(m) ((fx32)((m) * 65536))

/* Lines (metres). The edge lines sit a little inside the road edge. */
#define EDGE_INSET  FXM(0.35)
#define EDGE_WIDTH  FXM(0.30)
#define DASH_WIDTH  FXM(0.20)
#define DASH_PERIOD 4 /* segments: two painted, two bare (~3.8 m each) */
#define SKID_WIDTH  FXM(0.22)
#define SKID_TRACK  FXM(1.50) /* between the two tyres of a pair */
/* Curves: a segment turns by more than ~1.4 degrees (sin = 0.025). Skid
 * marks start this many segments before a curve and end this many after. */
#define CURVE_SIN   FXM(0.025)
#define SKID_LEAD   12
/* Line pieces: 4 segments on straights; in curves 2 near the car (the
 * chord of 4 is 0.2 m off a 40 m radius) and 4 further away. */
#define NEAR_SEGMENTS 16

enum { LOD_BOTH = 0, LOD_NEAR = 1, LOD_FAR = 2 };

static vrx_road_mark g_marks[VRX_ROAD_MARKS_MAX];
/* Saturn: marks by layer, then by segment; g_bucket[layer][b] is the first
 * of that layer at segment b * BUCKET or later, g_bucket[layer][nb] its end
 * (D-MARK-1: looking through every mark each picture cost 4 ms). */
#define BUCKET 16
#define LAYERS 3
static uint16_t g_bucket[LAYERS][VRX_TRACK_MAX_SEGMENTS / BUCKET + 1];
static int g_buckets;
static int g_count;
static fx32 g_points[VRX_ROAD_MARKS_MAX_POINTS][3];
static int g_point_count;
/* Saturn: each corner is moved into view space once per picture. */
static vrx_view_vertex g_view[VRX_ROAD_MARKS_MAX_POINTS];
static uint16_t g_view_stamp[VRX_ROAD_MARKS_MAX_POINTS];
static uint16_t g_stamp;
static int g_segments;
static uint32_t g_seed;

/* Same numbers on every platform. */
static uint32_t rnd(void)
{
    g_seed = g_seed * 1664525u + 1013904223u;
    return g_seed >> 8;
}

/* lo .. hi inclusive. */
static int rnd_int(int lo, int hi)
{
    return lo + (int)(rnd() % (uint32_t)(hi - lo + 1));
}

/* lo .. hi in fixed point. */
static fx32 rnd_fx(fx32 lo, fx32 hi)
{
    return lo + (fx32)(rnd() % (uint32_t)(hi - lo + 1));
}

static int wrap(int i)
{
    i %= g_segments;
    return i < 0 ? i + g_segments : i;
}

/* Road point `along` segments from segment 0 (Q16.16, any value: wraps),
 * `across` metres to the right of the centre line. */
static void road_point(fx32 along, fx32 across, fx32 out[3])
{
    const vrx_track_segment *segs = vrx_track_segments();
    int i = wrap((int)(along >> 16));
    const vrx_track_segment *a = &segs[i], *b = &segs[wrap(i + 1)];
    fx32 f = along & 0xFFFF;
    fx32 tx = a->tangent[0] + fx32_mul(b->tangent[0] - a->tangent[0], f);
    fx32 tz = a->tangent[2] + fx32_mul(b->tangent[2] - a->tangent[2], f);
    int k;

    for (k = 0; k < 3; k++) {
        out[k] = a->center[k] + fx32_mul(b->center[k] - a->center[k], f);
    }
    /* Right of a heading (tx, tz) is (tz, -tx): +X right, +Z forward. */
    out[0] += fx32_mul(tz, across);
    out[2] -= fx32_mul(tx, across);
}

static fx32 half_width(int segment)
{
    return vrx_track_segments()[wrap(segment)].width / 2;
}

/* Index of a corner, the same as one of the last few made when they
 * coincide; -1 when full. */
static int point_at(fx32 along, fx32 across)
{
    fx32 p[3];
    int i;

    road_point(along, across, p);
    for (i = g_point_count - 1; i >= 0 && i >= g_point_count - 12; i--) {
        if (g_points[i][0] == p[0] && g_points[i][1] == p[1] &&
            g_points[i][2] == p[2]) {
            return i;
        }
    }
    if (g_point_count >= VRX_ROAD_MARKS_MAX_POINTS) {
        return -1;
    }
    g_points[g_point_count][0] = p[0];
    g_points[g_point_count][1] = p[1];
    g_points[g_point_count][2] = p[2];
    return g_point_count++;
}

static fx32 fx_abs(fx32 a)
{
    return a < 0 ? -a : a;
}

/* One quad from a0 to a1 (segments, Q16.16): across x0 at a0 and x1 at a1,
 * w wide. */
static void add_strip(fx32 a0, fx32 a1, fx32 x0, fx32 x1, fx32 w,
                      vrx_color color, int layer, int lod)
{
    vrx_road_mark *m;
    int v[4], k;

    if (g_count >= VRX_ROAD_MARKS_MAX) {
        return;
    }
    m = &g_marks[g_count];
    v[0] = point_at(a0, x0 - w / 2);
    v[1] = point_at(a0, x0 + w / 2);
    v[2] = point_at(a1, x1 + w / 2);
    v[3] = point_at(a1, x1 - w / 2);
    if (v[0] < 0 || v[1] < 0 || v[2] < 0 || v[3] < 0) {
        return;
    }
    m->centre[0] = m->centre[1] = m->radius = 0;
    for (k = 0; k < 4; k++) {
        m->v[k] = (uint16_t)v[k];
        m->centre[0] += g_points[v[k]][0] / 4;
        m->centre[1] += g_points[v[k]][2] / 4;
    }
    for (k = 0; k < 4; k++) {
        /* The larger side plus half the smaller: never less than the
         * distance, at most 1.12 times it. */
        fx32 dx = fx_abs(g_points[v[k]][0] - m->centre[0]);
        fx32 dz = fx_abs(g_points[v[k]][2] - m->centre[1]);
        fx32 r = dx > dz ? dx + dz / 2 : dz + dx / 2;

        m->radius = r > m->radius ? r : m->radius;
    }
    m->segment = (uint16_t)wrap((int)(a0 >> 16));
    m->span = (uint8_t)(((a1 + 0xFFFF) >> 16) - (a0 >> 16));
    m->color = (uint8_t)color;
    m->layer = (uint8_t)layer;
    m->lod = (uint8_t)lod;
    m->reach = (uint8_t)(layer == 2 ? VRX_ROAD_MARKS_AHEAD_SKID
                                    : VRX_ROAD_MARKS_AHEAD);
    g_count++;
}

/* sin of the turn from segment i to i + 1, + = right. */
static fx32 turn_at(int i)
{
    const vrx_track_segment *segs = vrx_track_segments();
    const fx32 *a = segs[wrap(i)].tangent, *b = segs[wrap(i + 1)].tangent;

    return fx32_mul(a[2], b[0]) - fx32_mul(a[0], b[2]);
}

static int is_curve(int i)
{
    fx32 t = turn_at(i);

    return t > CURVE_SIN || t < -CURVE_SIN;
}

/* Strip along segments first .. first + n - 1 at a fixed offset, in pieces
 * of 4 segments on straights; in curves 2 near the car and 4 far. */
static void add_line(int first, int n, fx32 across, fx32 w)
{
    int s;

    for (s = first; s < first + n; s += 4) {
        int len = first + n - s < 4 ? first + n - s : 4;
        int curve = 0, k;

        for (k = 0; k < len; k++) {
            curve |= is_curve(s + k);
        }
        if (!curve || len <= 2) {
            add_strip((fx32)s << 16, (fx32)(s + len) << 16, across, across, w,
                      VRX_COLOR_ROAD_LINE, 1, LOD_BOTH);
            continue;
        }
        add_strip((fx32)s << 16, (fx32)(s + 2) << 16, across, across, w,
                  VRX_COLOR_ROAD_LINE, 1, LOD_NEAR);
        add_strip((fx32)(s + 2) << 16, (fx32)(s + len) << 16, across, across,
                  w, VRX_COLOR_ROAD_LINE, 1, LOD_NEAR);
        add_strip((fx32)s << 16, (fx32)(s + len) << 16, across, across, w,
                  VRX_COLOR_ROAD_LINE, 1, LOD_FAR);
    }
}

/* Segments within `margin` of the start line. */
static int near_start(int s, int margin)
{
    int d = wrap(s - (int)vrx_track_get()->checkpoints[0]);

    return d <= margin || d >= g_segments - margin;
}

static void add_patches(void)
{
    int s = rnd_int(0, 12), end = g_segments;

    while (s < end) {
        int len = rnd_int(5, 16), kind = rnd_int(0, 3), k;
        vrx_color color = rnd_int(0, 1) ? VRX_COLOR_PATCH_LIGHT
                                        : VRX_COLOR_PATCH_DARK;
        int clash = 0;

        if (s + len > end) {
            break;
        }
        for (k = -2; k < len + 2; k++) {
            clash |= near_start(s + k, 2);
        }
        if (!clash) {
            fx32 hw = half_width(s) - FXM(0.05);
            fx32 lo, hi;
            int n;

            switch (kind) {
            case 0: lo = -hw; hi = hw; break;        /* full width */
            case 1: lo = -hw; hi = 0; break;         /* left half */
            case 2: lo = 0; hi = hw; break;          /* right half */
            default: lo = -hw / 2; hi = hw / 2; break; /* middle band */
            }
            for (k = 0; k < len; k += n) {
                n = len - k < 4 ? len - k : 4;
                /* In curves 2, so the chord stays on the road. */
                if (n > 2 && (is_curve(s + k) || is_curve(s + k + 1) ||
                              is_curve(s + k + 2))) {
                    n = 2;
                }

                add_strip((fx32)(s + k) << 16, (fx32)(s + k + n) << 16,
                          (lo + hi) / 2, (lo + hi) / 2, hi - lo, color, 0,
                          LOD_BOTH);
            }
        }
        s += len + rnd_int(6, 22);
    }
}

static void add_lines(void)
{
    int s;

    add_line(0, g_segments, -(half_width(0) - EDGE_INSET), EDGE_WIDTH);
    add_line(0, g_segments, half_width(0) - EDGE_INSET, EDGE_WIDTH);
    for (s = 0; s < g_segments; s += DASH_PERIOD) {
        if (!near_start(s, 2) && !near_start(s + 1, 2)) {
            add_strip((fx32)s << 16, (fx32)(s + DASH_PERIOD / 2) << 16, 0, 0,
                      DASH_WIDTH, VRX_COLOR_ROAD_LINE, 1, LOD_BOTH);
            g_marks[g_count - 1].reach = VRX_ROAD_MARKS_AHEAD_DASH;
        }
    }
}

/* One pair (or a single streak) of skid marks starting at segment s. */
static void add_skid(int s)
{
    int len = rnd_int(3, 12); /* segments, ~6..23 m */
    fx32 hw = half_width(s) - FXM(1.2);
    fx32 x0 = rnd_fx(-hw + SKID_TRACK, hw - SKID_TRACK);
    /* Sideways drift over the length: from along the road to a sharp
     * slant, either way. */
    fx32 x1 = x0 + rnd_fx(FXM(-3.0), FXM(3.0));
    fx32 a0 = ((fx32)s << 16) + rnd_fx(0, VRX_ONE - 1);
    fx32 a1 = a0 + ((fx32)len << 16);
    int pair = rnd_int(0, 3) != 0;

    if (x1 > hw - SKID_TRACK) {
        x1 = hw - SKID_TRACK;
    } else if (x1 < -hw + SKID_TRACK) {
        x1 = -hw + SKID_TRACK;
    }
    if (pair) {
        add_strip(a0, a1, x0 - SKID_TRACK / 2, x1 - SKID_TRACK / 2,
                  SKID_WIDTH, VRX_COLOR_SKID, 2, LOD_BOTH);
        add_strip(a0, a1, x0 + SKID_TRACK / 2, x1 + SKID_TRACK / 2,
                  SKID_WIDTH, VRX_COLOR_SKID, 2, LOD_BOTH);
    } else {
        add_strip(a0, a1, x0, x1, SKID_WIDTH, VRX_COLOR_SKID, 2, LOD_BOTH);
    }
}

static void add_skids(void)
{
    int start = 0, n = 0, made = 0;

    /* Start the walk on a straight so no curve is cut in two. */
    while (start < g_segments && is_curve(start)) {
        start++;
    }
    if (start == g_segments) {
        return;
    }
    while (n < g_segments) {
        int first, last, k;

        if (!is_curve(start + n)) {
            n++;
            continue;
        }
        first = start + n; /* the curve: first .. last, not wrapped */
        while (n < g_segments && is_curve(start + n)) {
            n++;
        }
        last = start + n - 1;
        /* Before, in and after it: a pair every 2 to 5 segments, then
         * every third one taken away again (owner 2026-12-21: too many),
         * so the others stay where they were. */
        for (k = first - SKID_LEAD; k <= last + SKID_LEAD;
             k += rnd_int(2, 5)) {
            int marks = g_count, points = g_point_count;

            add_skid(k);
            if (++made % 3 == 0) {
                g_count = marks;
                g_point_count = points;
            }
        }
    }
}

/* Marks in layer order, each layer by segment (insertion sort: once per
 * circuit, a few hundred marks, mostly in order already); then the bucket
 * table. */
static void sort_and_bucket(void)
{
    int i, j, layer, b;

    for (i = 1; i < g_count; i++) {
        vrx_road_mark m = g_marks[i];
        unsigned key = (unsigned)m.layer * 65536u + m.segment;

        for (j = i - 1; j >= 0 &&
             (unsigned)g_marks[j].layer * 65536u + g_marks[j].segment > key;
             j--) {
            g_marks[j + 1] = g_marks[j];
        }
        g_marks[j + 1] = m;
    }
    g_buckets = (g_segments + BUCKET - 1) / BUCKET;
    i = 0;
    for (layer = 0; layer < LAYERS; layer++) {
        for (b = 0; b <= g_buckets; b++) {
            while (i < g_count && g_marks[i].layer == layer &&
                   (b == g_buckets || g_marks[i].segment < b * BUCKET)) {
                i++;
            }
            g_bucket[layer][b] = (uint16_t)i;
        }
    }
}

int vrx_road_marks_init(int enabled)
{
    const vrx_track *trk = vrx_track_get();

    g_count = 0;
    g_point_count = 0;
    g_segments = 0;
    if (!enabled || trk == NULL || vrx_track_segments() == NULL ||
        trk->header.segment_count < 16 || vrx_track_has_relief()) {
        return 0;
    }
    g_segments = trk->header.segment_count;
    g_seed = 0x56525831u; /* "VRX1" */
    add_patches();
    add_lines();
    add_skids();
    sort_and_bucket();
    return g_count;
}

int vrx_road_marks_count(void)
{
    return g_count;
}

const vrx_road_mark *vrx_road_marks(void)
{
    return g_marks;
}

const fx32 *vrx_road_marks_point(int index)
{
    return g_points[index];
}

/* PC: the near pieces everywhere (vrx_render.c skips LOD_FAR). */
int vrx_road_marks_far_only(int index)
{
    return index >= 0 && index < g_count && g_marks[index].lod == LOD_FAR;
}

static void add_one(vrx_quad_list *list, const vrx_view *view,
                    int near_segment, const vrx_road_mark *m);

void vrx_road_marks_quads_add(vrx_quad_list *list, const vrx_view *view,
                              int near_segment)
{
    /* Buckets from one before the window (a mark that starts behind it may
     * reach into it: the longest spans 13 segments) to past its end. */
    int first = near_segment - VRX_ROAD_MARKS_BEHIND - BUCKET;
    int buckets = (VRX_ROAD_MARKS_BEHIND + VRX_ROAD_MARKS_AHEAD) / BUCKET + 3;
    int i, layer, n;

    if (g_count == 0 || near_segment < 0 || near_segment >= g_segments) {
        return;
    }
    if (++g_stamp == 0) { /* wrapped: forget every corner */
        for (i = 0; i < g_point_count; i++) {
            g_view_stamp[i] = 0;
        }
        g_stamp = 1;
    }
    first = (first < 0 ? first + g_segments : first) / BUCKET;
    buckets = buckets > g_buckets ? g_buckets : buckets;
    for (layer = 0; layer < LAYERS; layer++) {
        for (n = 0; n < buckets; n++) {
            int b = first + n >= g_buckets ? first + n - g_buckets : first + n;

            for (i = g_bucket[layer][b]; i < g_bucket[layer][b + 1]; i++) {
                add_one(list, view, near_segment, &g_marks[i]);
            }
        }
    }
}

/* One mark of vrx_road_marks_quads_add, unless it is outside the window or
 * the picture. */
static void add_one(vrx_quad_list *list, const vrx_view *view,
                    int near_segment, const vrx_road_mark *m)
{
    int d = (int)m->segment - near_segment + VRX_ROAD_MARKS_BEHIND;
    const vrx_view_vertex *v[4];
    fx32 dx, dz, ahead, side;
    int k;

    d += d < 0 ? g_segments : d >= g_segments ? -g_segments : 0;
    /* Starts too far ahead, unless it starts behind and reaches the
     * window. */
    if (d + m->span < g_segments && d > VRX_ROAD_MARKS_BEHIND + m->reach) {
        return;
    }
    if (m->lod != LOD_BOTH &&
        (m->lod == LOD_NEAR) !=
            (d < VRX_ROAD_MARKS_BEHIND + NEAR_SEGMENTS ||
             d + m->span >= g_segments)) {
        return;
    }
    /* Off the picture: behind the camera, or outside the 90 degree
     * field of view on either side, with the radius as margin. */
    dx = m->centre[0] - view->pos[0];
    dz = m->centre[1] - view->pos[2];
    ahead = fx32_mul(dx, view->sin_yaw) + fx32_mul(dz, view->cos_yaw);
    side = fx32_mul(dx, view->cos_yaw) - fx32_mul(dz, view->sin_yaw);
    if (view->steep) {
        /* Top-down cameras (D-CAMSW-2): below and behind show too. */
        if (!vrx_view_steep_visible(view, m->centre[0], m->centre[1],
                                    m->radius)) {
            return;
        }
    } else if (ahead < -m->radius ||
               fx_abs(side) > ahead + m->radius + m->radius / 2) {
        return;
    }
    for (k = 0; k < 4; k++) {
        int p = m->v[k];

        if (g_view_stamp[p] != g_stamp) {
            vrx_view_point(view, g_points[p][0], g_points[p][1],
                           g_points[p][2], &g_view[p]);
            g_view_stamp[p] = g_stamp;
        }
        v[k] = &g_view[p];
    }
    vrx_quad_add(list, v[0], v[1], v[2], v[3], m->color);
}
