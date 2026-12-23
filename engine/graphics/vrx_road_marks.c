/* Road marks (D-MARK-1). See vrx_road_marks.h. Fixed point only: the
 * Saturn builds this file too. */

#include "graphics/vrx_road_marks.h"

#include <stddef.h>

#include "graphics/vrx_night.h"
#include "graphics/vrx_palette.h"
#include "math/fx_trig.h"
#include "world/vrx_raised.h"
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
/* Off-road marks (D-OFFM-1): drawn with the road, window in segments. */
static int g_offroad;
static int g_window = -1;  /* segment the window starts from, -1 none */
static int g_behind = VRX_ROAD_MARKS_BEHIND;
static int g_reach_max;    /* segments */
static int g_span_max;     /* segments */
static int g_both_ways;    /* vrx_road_marks_both_ways */
static fx32 g_seg_len;     /* m, mean */
static uint16_t g_order[VRX_ROAD_MARKS_MAX];
static uint16_t g_seg_first[VRX_TRACK_MAX_SEGMENTS + 1];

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

    fx_turn bank = (fx_turn)(a->banking +
                             fx32_mul(b->banking - a->banking, f));

    for (k = 0; k < 3; k++) {
        out[k] = a->center[k] + fx32_mul(b->center[k] - a->center[k], f);
    }
    if (bank != 0) {
        /* + banking raises the left edge (vrx_track_mesh). */
        out[1] -= fx32_mul(fx_sin(bank), across);
        across = fx32_mul(fx_cos(bank), across);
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

static void offroad_marks(const vrx_track_feature *features,
                          int feature_count);
static void asphalt_relief_marks(void);

int vrx_road_marks_init_circuit(int kind, const vrx_track_feature *features,
                                int feature_count)
{
    const vrx_track *trk = vrx_track_get();
    int i;

    g_count = 0;
    g_point_count = 0;
    g_segments = 0;
    g_offroad = 0;
    g_window = -1;
    g_behind = VRX_ROAD_MARKS_BEHIND;
    if (trk == NULL || vrx_track_segments() == NULL ||
        trk->header.segment_count < 16 ||
        (kind != VRX_ROAD_MARKS_ASPHALT && kind != VRX_ROAD_MARKS_OFFROAD)) {
        return 0;
    }
    g_segments = trk->header.segment_count;
    if (kind == VRX_ROAD_MARKS_ASPHALT && !vrx_track_has_relief()) {
        g_seed = 0x56525831u; /* "VRX1" */
        add_patches();
        add_lines();
        add_skids();
        sort_and_bucket();
        return g_count;
    }
    g_offroad = 1;
    g_seed = 0x56525832u; /* "VRX2" */
    if (kind == VRX_ROAD_MARKS_ASPHALT) {
        asphalt_relief_marks();
    } else {
        offroad_marks(features, feature_count);
    }
    sort_and_bucket();
    /* By segment, each segment's marks in layer order (the marks are in
     * layer order, each layer by segment: a stable count sort). */
    for (i = 0; i <= g_segments; i++) {
        g_seg_first[i] = 0;
    }
    g_reach_max = g_span_max = 0;
    for (i = 0; i < g_count; i++) {
        g_seg_first[g_marks[i].segment + 1]++;
        g_reach_max = g_marks[i].reach > g_reach_max ? g_marks[i].reach
                                                     : g_reach_max;
        g_span_max = g_marks[i].span > g_span_max ? g_marks[i].span
                                                  : g_span_max;
    }
    for (i = 0; i < g_segments; i++) {
        g_seg_first[i + 1] += g_seg_first[i];
    }
    {
        static uint16_t fill[VRX_TRACK_MAX_SEGMENTS];

        for (i = 0; i < g_segments; i++) {
            fill[i] = g_seg_first[i];
        }
        for (i = 0; i < g_count; i++) {
            g_order[fill[g_marks[i].segment]++] = (uint16_t)i;
        }
    }
    return g_count;
}

int vrx_road_marks_init(int kind)
{
    return vrx_road_marks_init_circuit(kind, NULL, 0);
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

void vrx_road_marks_both_ways(int on)
{
    g_both_ways = on;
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

    if (g_both_ways) {
        first -= VRX_ROAD_MARKS_AHEAD;
        buckets += VRX_ROAD_MARKS_AHEAD / BUCKET;
    }
    if (g_count == 0 || g_offroad || near_segment < 0 ||
        near_segment >= g_segments) {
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

/* At night a mark that starts in light and ends in the dark, or the other way
 * round, goes in three pieces: the road under it is lit in short ones, and
 * over its whole length the mark would shine where the road is dark
 * (D-NGT-3). 0 = it needs none of that. */
#define LIGHT_PIECES 3
#define LIGHT_STEP   4 /* levels */

static int light_differs(const vrx_quad_list *list, const vrx_view_vertex *a,
                         const vrx_view_vertex *b)
{
    int d = (int)vrx_view_light(list, a) - (int)vrx_view_light(list, b);

    return d > LIGHT_STEP || d < -LIGHT_STEP;
}

static int add_lit(vrx_quad_list *list, const vrx_view_vertex *const v[4],
                   uint16_t color)
{
    vrx_view_vertex row[2][2];
    int i, k;

    if (!light_differs(list, v[0], v[3]) &&
        !light_differs(list, v[1], v[2])) {
        return 0;
    }
    row[0][0] = *v[0];
    row[0][1] = *v[1];
    for (i = 1; i <= LIGHT_PIECES; i++) {
        vrx_view_vertex *from = row[(i - 1) & 1], *to = row[i & 1];

        for (k = 0; k < 2; k++) {
            const vrx_view_vertex *a = v[k], *b = v[3 - k];
            fx32 q = i * (VRX_ONE / LIGHT_PIECES);

            to[k].x = a->x + fx32_mul(b->x - a->x, q);
            to[k].y = a->y + fx32_mul(b->y - a->y, q);
            to[k].z = a->z + fx32_mul(b->z - a->z, q);
            vrx_view_project(&to[k]);
        }
        vrx_quad_add(list, &from[0], &from[1], &to[1], &to[0], color);
    }
    return 1;
}

/* One mark of vrx_road_marks_quads_add, unless it is outside the window or
 * the picture. */
static void add_one(vrx_quad_list *list, const vrx_view *view,
                    int near_segment, const vrx_road_mark *m)
{
    int d = (int)m->segment - near_segment + g_behind;
    const vrx_view_vertex *v[4];
    fx32 dx, dz, ahead, side;
    int k;

    d += d < 0 ? g_segments : d >= g_segments ? -g_segments : 0;
    if (g_both_ways) {
        int back;

        d -= g_behind;
        d -= d > g_segments / 2 ? g_segments : 0;
        back = -d - m->span; /* from its near end */
        if (d > m->reach || back > m->reach ||
            (m->lod != LOD_BOTH &&
             (m->lod == LOD_NEAR) !=
                 (d < NEAR_SEGMENTS && back < NEAR_SEGMENTS))) {
            return;
        }
    } else if (d + m->span < g_segments && d > g_behind + m->reach) {
        /* Starts too far ahead, unless it starts behind and reaches the
         * window. */
        return;
    } else if (m->lod != LOD_BOTH &&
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
    if (vrx_night_on && vrx_night_unlit == 0 &&
        m->color != VRX_COLOR_ROAD_LINE) {
        /* Skid marks do not show on a road in the dark. Patches are left
         * out: one as wide as the road is lit at its corners only and would
         * cover the beam in the middle. */
        fx32 r = m->radius + 2 * VRX_ONE;
        fx32 x = view->zoom > 0 ? fx32_mul(side, view->zoom) : side;
        fx32 rx = view->zoom > 0 ? fx32_mul(r, view->zoom) : r;

        if (m->color == VRX_COLOR_PATCH_LIGHT ||
            m->color == VRX_COLOR_PATCH_DARK ||
            !vrx_night_reach(list, x - rx, x + rx, ahead - r, ahead + r,
                             VRX_NIGHT_NOBODY)) {
            return;
        }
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
    if (!vrx_night_on ||
        !vrx_night_reach_quad(list, v[0], v[1], v[2], v[3], 0) ||
        !add_lit(list, v, m->color)) {
        vrx_quad_add(list, v[0], v[1], v[2], v[3], m->color);
    }
}

/* ---- Off-road marks (D-OFFM-1) --------------------------------------- */

#define OFF_RUT_WIDTH   FXM(0.28)
#define OFF_RUT_TRACK   FXM(1.60) /* between the two ruts of a pair */
#define OFF_PIECE       FXM(4.0)  /* longest piece of a mark, m */
#define OFF_FLAT_Y      FXM(0.03) /* a piece stays this close to the road */
#define OFF_RUT_XZ      FXM(0.10) /* ... and this close to its path */
#define OFF_SLIDE_XZ    FXM(0.25)
#define OFF_LINE_M      FXM(12)   /* ruts lean in over this, either way */
#define OFF_LEAN_FULL   FXM(1.2)  /* rad of turn in it: fully inside */
#define OFF_SLIDE_LEAD  FXM(10)   /* m before and after a curve's ends */
#define OFF_START_CLEAR FXM(6)    /* no ruts this near the start line */
/* Saturn: drawn up to this far ahead (m). Each corner costs ~15 us. */
#define OFF_REACH_RUT    FXM(20)
#define OFF_REACH_SLIDE  FXM(22)
#define OFF_REACH_KERB   FXM(20)
#define OFF_REACH_BUMP   FXM(35)
#define OFF_REACH_STONE  FXM(12)
#define OFF_REACH_BRIDGE FXM(25)

/* Segments in `m` metres, at least 1. */
static int segs_for(fx32 m)
{
    int n = (int)((fx32_div(m, g_seg_len) + 0x8000) >> 16);

    return n < 1 ? 1 : n;
}

static uint8_t reach_for(fx32 m)
{
    int n = segs_for(m);

    return (uint8_t)(n > 250 ? 250 : n);
}

/* 1 when the road between a0 and a1 (segments, Q16.16) at across x0 .. x1
 * stays within OFF_FLAT_Y and `xz` of the straight piece. */
static int chord_ok(fx32 a0, fx32 a1, fx32 x0, fx32 x1, fx32 xz)
{
    fx32 p0[3], p1[3], q[3];
    fx32 span = a1 - a0;
    int s, k;

    road_point(a0, x0, p0);
    road_point(a1, x1, p1);
    for (s = (int)(a0 >> 16) + 1; ((fx32)s << 16) < a1; s++) {
        fx32 f = fx32_div(((fx32)s << 16) - a0, span);
        fx32 d[3];

        road_point((fx32)s << 16, x0 + fx32_mul(x1 - x0, f), q);
        for (k = 0; k < 3; k++) {
            d[k] = fx_abs(q[k] - (p0[k] + fx32_mul(p1[k] - p0[k], f)));
        }
        if (d[1] > OFF_FLAT_Y || d[0] > xz || d[2] > xz) {
            return 0;
        }
    }
    return 1;
}

static int is_mud(fx32 along)
{
    return vrx_track_segments()[wrap((int)(along >> 16))].surface_type ==
           VRX_SURFACE_MUD;
}

/* e, or less so a piece from a does not cross the end of a block of the
 * raised stretch (vrx_raised): a block is drawn with its cars, and a mark
 * reaching from a nearer block would cover them. */
static fx32 block_cut(fx32 a, fx32 e)
{
    const vrx_raised *r = vrx_raised_get();
    int k, n, cut;

    if (r == NULL || r->count == 0) {
        return e;
    }
    n = r->count * VRX_RAISED_SEGMENTS;
    k = wrap((int)(a >> 16) - r->first_segment);
    if (k < n) {
        cut = (k / VRX_RAISED_SEGMENTS + 1) * VRX_RAISED_SEGMENTS; /* end */
    } else {
        cut = g_segments; /* where the stretch starts again */
    }
    /* In segments from a's segment, then back to Q16.16 along. */
    {
        fx32 limit = ((fx32)((int)(a >> 16) + (cut - k)) << 16);

        return e < limit ? e : limit;
    }
}

/* A mark from a0 to a1 (segments, Q16.16) at across x0 .. x1, cut into
 * pieces of up to `piece` metres that stay on the road. Ruts turn darker in
 * mud. */
static void add_path_pieces(fx32 a0, fx32 a1, fx32 x0, fx32 x1, fx32 w,
                            vrx_color color, int layer, uint8_t reach,
                            fx32 xz, fx32 piece)
{
    fx32 longest = (fx32)segs_for(piece) << 16;
    fx32 a = a0, xa = x0;

    while (a < a1 && g_count < VRX_ROAD_MARKS_MAX) {
        fx32 e = block_cut(a, a + longest < a1 ? a + longest : a1);
        fx32 xe = x0 + fx32_mul(x1 - x0, fx32_div(e - a0, a1 - a0));
        int before = g_count;

        while (e - a > VRX_ONE / 2 && !chord_ok(a, e, xa, xe, xz)) {
            e = a + (e - a) / 2;
            xe = x0 + fx32_mul(x1 - x0, fx32_div(e - a0, a1 - a0));
        }
        add_strip(a, e, xa, xe, w,
                  color == VRX_COLOR_RUT && is_mud(a) ? VRX_COLOR_MUD_RUT
                                                      : color,
                  layer, LOD_BOTH);
        if (g_count > before) {
            g_marks[g_count - 1].reach = reach;
        }
        a = e;
        xa = xe;
    }
}

static void add_path(fx32 a0, fx32 a1, fx32 x0, fx32 x1, fx32 w,
                     vrx_color color, int layer, uint8_t reach, fx32 xz)
{
    add_path_pieces(a0, a1, x0, x1, w, color, layer, reach, xz, OFF_PIECE);
}

/* A band across the whole road from a0 to a1. */
static void add_band(fx32 a0, fx32 a1, vrx_color color, int layer,
                     uint8_t reach)
{
    fx32 hw = half_width((int)(a0 >> 16)) - FXM(0.05);

    add_path(a0, a1, 0, 0, 2 * hw, color, layer, reach, OFF_RUT_XZ);
}

/* Segment s lies on the bridge deck (vrx_raised, over another road). */
static int on_deck(int s)
{
    const vrx_raised *r = vrx_raised_get();
    int k;

    if (r == NULL || r->open_first > r->open_last) {
        return 0;
    }
    k = wrap(s - r->first_segment) / VRX_RAISED_SEGMENTS;
    return k >= r->open_first && k <= r->open_last;
}

/* Two ruts along a line that leans into the curves, with breaks. */
static void add_ruts(void)
{
    static fx32 lean[VRX_TRACK_MAX_SEGMENTS];
    int w = segs_for(OFF_LINE_M), piece = segs_for(OFF_PIECE);
    int clear = segs_for(OFF_START_CLEAR);
    uint8_t reach = reach_for(OFF_REACH_RUT);
    fx32 sum = 0, wob = 0;
    int s, k;

    for (k = -w; k <= w; k++) {
        sum += turn_at(k);
    }
    for (s = 0; s < g_segments; s++) {
        fx32 hw = half_width(s) - OFF_RUT_TRACK / 2 - FXM(0.9);
        fx32 x = fx32_mul(fx32_div(sum, OFF_LEAN_FULL), hw);

        lean[s] = x > hw ? hw : x < -hw ? -hw : x;
        sum += turn_at(s + w + 1) - turn_at(s - w);
    }
    for (s = 0; s < g_segments; s += piece) {
        int e = s + piece < g_segments ? s + piece : g_segments;
        fx32 x0 = lean[s] + wob, x1, next = rnd_fx(FXM(-0.3), FXM(0.3));
        int skip = rnd_int(0, 4) == 0 && !is_mud((fx32)s << 16);

        x1 = lean[wrap(e)] + next;
        wob = next;
        /* Gravel keeps no ruts: it has its loose stones. */
        if (skip || near_start(s, clear) || near_start(e, clear) ||
            on_deck(s) || on_deck(e - 1) ||
            vrx_track_segments()[s].surface_type == VRX_SURFACE_GRAVEL) {
            continue;
        }
        add_path((fx32)s << 16, (fx32)e << 16, x0 - OFF_RUT_TRACK / 2,
                 x1 - OFF_RUT_TRACK / 2, OFF_RUT_WIDTH, VRX_COLOR_RUT, 1,
                 reach, OFF_RUT_XZ);
        add_path((fx32)s << 16, (fx32)e << 16, x0 + OFF_RUT_TRACK / 2,
                 x1 + OFF_RUT_TRACK / 2, OFF_RUT_WIDTH, VRX_COLOR_RUT, 1,
                 reach, OFF_RUT_XZ);
    }
}

/* One pair of slide marks from segment s, drifting sideways. */
static void add_slide(int s)
{
    fx32 hw = half_width(s) - OFF_RUT_TRACK / 2 - FXM(0.8);
    fx32 x0 = rnd_fx(-hw, hw);
    fx32 x1 = x0 + rnd_fx(FXM(-2.5), FXM(2.5));
    fx32 a0 = ((fx32)s << 16) + rnd_fx(0, VRX_ONE - 1);
    fx32 a1 = a0 + ((fx32)segs_for(rnd_fx(FXM(4), FXM(9))) << 16);
    uint8_t reach = reach_for(OFF_REACH_SLIDE);

    x1 = x1 > hw ? hw : x1 < -hw ? -hw : x1;
    add_path(a0, a1, x0 - OFF_RUT_TRACK / 2, x1 - OFF_RUT_TRACK / 2,
             OFF_RUT_WIDTH, VRX_COLOR_RUT, 2, reach, OFF_SLIDE_XZ);
    add_path(a0, a1, x0 + OFF_RUT_TRACK / 2, x1 + OFF_RUT_TRACK / 2,
             OFF_RUT_WIDTH, VRX_COLOR_RUT, 2, reach, OFF_SLIDE_XZ);
}

/* Slide marks where each curve starts and where it ends; kerbs on the
 * inside of banked curves, red and white blocks of about 3 m. */
static void add_curves(void)
{
    int lead = segs_for(OFF_SLIDE_LEAD), block = segs_for(FXM(3));
    int start = 0, n = 0, made = 0;

    while (start < g_segments && is_curve(start)) {
        start++;
    }
    if (start == g_segments) {
        return;
    }
    while (n < g_segments) {
        int first, last, s;
        fx32 turn = 0;

        if (!is_curve(start + n)) {
            n++;
            continue;
        }
        first = start + n;
        while (n < g_segments && is_curve(start + n)) {
            turn += turn_at(start + n);
            n++;
        }
        last = start + n - 1;
        if (last - first < 4) {
            continue; /* a kink */
        }
        add_slide(first - lead + rnd_int(0, lead));
        add_slide(last - rnd_int(0, lead));
        if (vrx_track_segments()[wrap((first + last) / 2)].banking == 0) {
            continue;
        }
        for (s = first; s + block <= last + 1; s += block) {
            fx32 x = half_width(s) - FXM(0.45);

            add_path((fx32)s << 16, (fx32)(s + block) << 16,
                     turn > 0 ? x : -x, turn > 0 ? x : -x, FXM(0.70),
                     made++ & 1 ? VRX_COLOR_ROAD_LINE
                                : (vrx_color)(VRX_COLOR_ROAD +
                                              VRX_SURFACE_KERBS),
                     1, reach_for(OFF_REACH_KERB), OFF_RUT_XZ);
        }
    }
}

/* Packed light dirt on the tops of whoops and big mounds and on jump lips,
 * dark scuffs where cars land after a jump. */
static void add_features(const vrx_track_feature *f, int count)
{
    uint8_t reach = reach_for(OFF_REACH_BUMP);
    int i, j;

    for (i = 0; i < count; i++, f++) {
        int start = vrx_track_feature_start(f); /* D-REV-1 */
        fx32 a = (fx32)start << 16, len = (fx32)f->length << 16;

        switch (f->kind) {
        case VRX_FEATURE_WHOOPS:
            for (j = 0; j < f->count; j++) {
                fx32 hump = len / f->count;
                fx32 c = a + hump * j + hump / 2;

                add_band(c - hump / 6, c + hump / 6, VRX_COLOR_DIRT_LIGHT, 0,
                         reach);
            }
            break;
        case VRX_FEATURE_MOUND:
            if (f->height >= FXM(0.5)) {
                add_band(a + len / 2 - len / 12, a + len / 2 + len / 12,
                         VRX_COLOR_DIRT_LIGHT, 0, reach);
            }
            break;
        case VRX_FEATURE_JUMP: {
            fx32 lip = a + fx32_mul(len, FXM(0.75));
            fx32 land = a + len + ((fx32)segs_for(FXM(1.5)) << 16);
            fx32 hw = half_width(start) - FXM(1.6);

            add_band(lip - fx32_mul(len, FXM(0.12)), lip,
                     VRX_COLOR_DIRT_LIGHT, 0, reach);
            for (j = 0; j < 3; j++) {
                fx32 x = rnd_fx(-hw, hw);
                fx32 a0 = land + rnd_fx(0, (fx32)segs_for(FXM(3)) << 16);

                add_path(a0, a0 + ((fx32)segs_for(rnd_fx(FXM(1.5), FXM(3)))
                                   << 16),
                         x, x + rnd_fx(FXM(-0.4), FXM(0.4)), FXM(0.45),
                         VRX_COLOR_RUT, 2, reach, OFF_RUT_XZ);
            }
            break;
        }
        default:
            break;
        }
    }
}

/* Loose stones on gravel: small lighter patches every 5 to 12 m. */
static void add_stones(void)
{
    uint8_t reach = reach_for(OFF_REACH_STONE);
    int s = rnd_int(0, 4);

    while (s < g_segments) {
        if (vrx_track_segments()[s].surface_type == VRX_SURFACE_GRAVEL &&
            !near_start(s, segs_for(FXM(3)))) {
            fx32 hw = half_width(s) - FXM(1.5);
            fx32 x = rnd_fx(-hw, hw);
            fx32 a0 = (fx32)s << 16;

            add_path(a0, a0 + ((fx32)segs_for(rnd_fx(FXM(1.5), FXM(4)))
                               << 16),
                     x, x + rnd_fx(FXM(-0.5), FXM(0.5)),
                     rnd_fx(FXM(1.0), FXM(2.5)), VRX_COLOR_GRAVEL_LIGHT, 0,
                     reach, OFF_RUT_XZ);
        }
        s += segs_for(rnd_fx(FXM(5), FXM(12)));
    }
}

/* Bridge: concrete deck, white edge lines, dark joints at each block end. */
static void add_bridge(void)
{
    const vrx_raised *r = vrx_raised_get();
    uint8_t reach = reach_for(OFF_REACH_BRIDGE);
    fx32 joint = fx32_div(FXM(0.25), g_seg_len);
    int k;

    if (r == NULL || r->open_first > r->open_last) {
        return;
    }
    for (k = r->open_first; k <= r->open_last; k++) {
        int s = wrap(r->first_segment + k * VRX_RAISED_SEGMENTS);
        fx32 a0 = (fx32)s << 16;
        fx32 a1 = a0 + ((fx32)VRX_RAISED_SEGMENTS << 16);
        fx32 x = half_width(s) - FXM(0.35);

        add_path(a0, a1, 0, 0, 2 * half_width(s) - FXM(0.1),
                 VRX_COLOR_CONCRETE, 0, reach, OFF_RUT_XZ);
        add_path(a0, a1, -x, -x, FXM(0.30), VRX_COLOR_ROAD_LINE, 1, reach,
                 OFF_RUT_XZ);
        add_path(a0, a1, x, x, FXM(0.30), VRX_COLOR_ROAD_LINE, 1, reach,
                 OFF_RUT_XZ);
        add_band(a1 - joint, a1, VRX_COLOR_SKID, 2, reach);
    }
}

/* Mean segment length and what is counted in it. */
static void relief_measure(void)
{
    const vrx_track_segment *segs = vrx_track_segments();
    int64_t lap = 0;
    int i;

    for (i = 0; i < g_segments; i++) {
        const fx32 *a = segs[i].center, *b = segs[wrap(i + 1)].center;
        fx32 dx = fx_abs(b[0] - a[0]), dz = fx_abs(b[2] - a[2]);

        /* Larger side plus a third of the smaller: within 6 %. */
        lap += dx > dz ? dx + dz / 3 : dz + dx / 3;
    }
    g_seg_len = (fx32)(lap / g_segments);
    g_behind = segs_for(FXM(4));
}

static void offroad_marks(const vrx_track_feature *features,
                          int feature_count)
{
    relief_measure();
    add_bridge();
    add_stones();
    add_features(features, feature_count);
    add_ruts();
    add_curves();
}

/* ---- Asphalt marks on a circuit with relief (D-ASP-2) ----------------- */

/* The asphalt set of add_patches, add_lines and add_skids in metres: these
 * circuits have segments of about 1.4 m, the test circuit 1.9 m. */
#define ASP_LINE_PIECE  FXM(9)
#define ASP_LINE_XZ     FXM(0.20)
#define ASP_SKID_XZ     FXM(0.30)
#define ASP_REACH_LINE  FXM(50)
#define ASP_REACH_DASH  FXM(40)
#define ASP_REACH_PATCH FXM(35)
#define ASP_REACH_SKID  FXM(28)

/* The deck has its own paint (add_bridge). */
static int span_on_deck(int first, int last)
{
    int s;

    for (s = first; s <= last; s++) {
        if (on_deck(wrap(s))) {
            return 1;
        }
    }
    return 0;
}

static void asphalt_lines(void)
{
    int period = segs_for(FXM(8)), side, s;
    uint8_t reach = reach_for(ASP_REACH_LINE);

    for (side = -1; side <= 1; side += 2) {
        fx32 x = side * (half_width(0) - EDGE_INSET);
        int from = 0;

        /* Runs between the ends of the deck. */
        for (s = 0; s <= g_segments; s++) {
            if (s == g_segments || on_deck(s)) {
                if (s > from) {
                    add_path_pieces((fx32)from << 16, (fx32)s << 16, x, x,
                                    EDGE_WIDTH, VRX_COLOR_ROAD_LINE, 1,
                                    reach, ASP_LINE_XZ, ASP_LINE_PIECE);
                }
                from = s + 1;
            }
        }
    }
    reach = reach_for(ASP_REACH_DASH);
    for (s = 0; s + period <= g_segments; s += period) {
        if (!near_start(s, 4) && !near_start(s + period / 2, 4) &&
            !span_on_deck(s, s + period / 2)) {
            add_path_pieces((fx32)s << 16, (fx32)(s + period / 2) << 16, 0, 0,
                            DASH_WIDTH, VRX_COLOR_ROAD_LINE, 1, reach,
                            ASP_SKID_XZ, ASP_LINE_PIECE);
        }
    }
}

static void asphalt_patches(void)
{
    uint8_t reach = reach_for(ASP_REACH_PATCH);
    int s = rnd_int(0, segs_for(FXM(20)));

    while (s < g_segments) {
        int len = segs_for(rnd_fx(FXM(9), FXM(28)));
        int kind = rnd_int(0, 3);
        vrx_color color = rnd_int(0, 1) ? VRX_COLOR_PATCH_LIGHT
                                        : VRX_COLOR_PATCH_DARK;

        if (s + len > g_segments) {
            break;
        }
        if (!near_start(s, 4) && !near_start(s + len, 4) &&
            !span_on_deck(s, s + len)) {
            fx32 hw = half_width(s) - FXM(0.15);
            fx32 lo = kind == 2 ? 0 : kind == 3 ? -hw / 2 : -hw;
            fx32 hi = kind == 1 ? 0 : kind == 3 ? hw / 2 : hw;

            add_path((fx32)s << 16, (fx32)(s + len) << 16, (lo + hi) / 2,
                     (lo + hi) / 2, hi - lo, color, 0, reach, OFF_RUT_XZ);
        }
        s += len + segs_for(rnd_fx(FXM(15), FXM(50)));
    }
}

/* A pair of skid marks, or one, from segment s, drifting sideways. */
static void asphalt_skid(int s)
{
    fx32 hw = half_width(s) - FXM(1.2) - SKID_TRACK;
    fx32 x0 = rnd_fx(-hw, hw), x1 = x0 + rnd_fx(FXM(-2.5), FXM(2.5));
    fx32 a0 = ((fx32)s << 16) + rnd_fx(0, VRX_ONE - 1);
    int len = segs_for(rnd_fx(FXM(5), FXM(16)));
    fx32 a1 = a0 + ((fx32)len << 16);
    uint8_t reach = reach_for(ASP_REACH_SKID);
    int pair = rnd_int(0, 3) != 0;

    if (span_on_deck(s, s + len + 1)) {
        return;
    }
    x1 = x1 > hw ? hw : x1 < -hw ? -hw : x1;
    if (pair) {
        add_path_pieces(a0, a1, x0 - SKID_TRACK / 2, x1 - SKID_TRACK / 2,
                        SKID_WIDTH, VRX_COLOR_SKID, 2, reach, ASP_SKID_XZ,
                        ASP_LINE_PIECE);
        add_path_pieces(a0, a1, x0 + SKID_TRACK / 2, x1 + SKID_TRACK / 2,
                        SKID_WIDTH, VRX_COLOR_SKID, 2, reach, ASP_SKID_XZ,
                        ASP_LINE_PIECE);
    } else {
        add_path_pieces(a0, a1, x0, x1, SKID_WIDTH, VRX_COLOR_SKID, 2, reach,
                        ASP_SKID_XZ, ASP_LINE_PIECE);
    }
}

/* Around the curves, as add_skids: from 10 m before to 10 m after each. */
static void asphalt_skids(void)
{
    int lead = segs_for(FXM(10)), s = 0;

    while (s < g_segments) {
        int k, near = 0;

        for (k = -lead; k <= lead && !near; k++) {
            near = is_curve(s + k);
        }
        if (near) {
            asphalt_skid(s);
        }
        s += segs_for(rnd_fx(FXM(9), FXM(20)));
    }
}

static void asphalt_relief_marks(void)
{
    relief_measure();
    add_bridge();
    asphalt_lines(); /* first: the lines must not run out of marks */
    asphalt_patches();
    asphalt_skids();
}

/* ---- Off-road marks on the Saturn, with the road ---------------------- */

void vrx_road_marks_begin(int window_segment)
{
    int i;

    g_window = g_offroad && window_segment >= 0 &&
                       window_segment < g_segments
                   ? window_segment
                   : -1;
    if (g_window >= 0 && ++g_stamp == 0) {
        for (i = 0; i < g_point_count; i++) {
            g_view_stamp[i] = 0;
        }
        g_stamp = 1;
    }
}

int vrx_road_marks_with_road(void)
{
    return g_offroad && g_count > 0;
}

void vrx_road_marks_range(vrx_quad_list *list, const vrx_view *view,
                          int first, int length)
{
    int d, k, i;

    if (g_window < 0 || length <= 0) {
        return;
    }
    d = wrap(first - g_window + g_behind);
    if (g_both_ways) {
        if (d > g_behind + g_reach_max &&
            d + length + g_span_max < g_segments - g_reach_max) {
            return;
        }
    } else if (d > g_behind + g_reach_max && d + length < g_segments) {
        return; /* all of it beyond the window */
    }
    for (k = 0; k < length; k++) {
        int s = wrap(first + k);

        for (i = g_seg_first[s]; i < g_seg_first[s + 1]; i++) {
            add_one(list, view, g_window, &g_marks[g_order[i]]);
        }
    }
}

void vrx_road_marks_tail(vrx_quad_list *list, const vrx_view *view,
                         int base)
{
    int from, length;

    if (g_window < 0) {
        return;
    }
    from = wrap(g_window - g_behind - g_span_max -
                (g_both_ways ? g_reach_max : 0));
    length = wrap(base - from);
    if (length < g_segments / 2) {
        vrx_road_marks_range(list, view, from, length);
    }
}
