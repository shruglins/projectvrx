/* Road quads (S4-5). See vrx_road_quads.h. */

#include "graphics/vrx_road_quads.h"

#include <stddef.h>

#include "graphics/vrx_road_marks.h"
#include "math/fx_vec3.h"
#include "world/vrx_raised.h"
#include "world/vrx_track.h"
#include "world/vrx_track_mesh.h"

/* Left and right edge point of a segment, in view space. */
typedef struct edge_pair {
    vrx_view_vertex left, right;
} edge_pair;

static fx32 g_edges[VRX_TRACK_MAX_SEGMENTS * 2 * 3];
static uint8_t g_colors[VRX_TRACK_MAX_SEGMENTS]; /* vrx_color */
static int g_count;
/* The road in stretches (D-SFD-1): most of the circuit is out of view, and one
 * test for each stretch finds that out. A point no edge of the stretch is
 * further from than `reach`. */
#define STRETCH 16 /* segments */
typedef struct stretch {
    fx32 at[3], reach;
} stretch;
static stretch g_stretch[VRX_TRACK_MAX_SEGMENTS / STRETCH + 1];
static int g_raised_first, g_raised_count; /* segments */
/* Segments per road piece near the car: 2 where segments are shorter than
 * 0.9 m (the Sidewinder, D-SW-7), so pieces are as long as on the older
 * circuits; 1 there. */
static int g_unit;
/* Off-road marks go right after the road piece they start on (D-OFFM-1):
 * set while pieces ahead of the car are drawn. */
static int g_marks_here;

static int wrap(int i)
{
    return i >= g_count ? i - g_count : i < 0 ? i + g_count : i;
}

/* Segments first .. first + STRETCH - 1: the middle of their edge points and
 * the sum of half the sizes, never less than the distance to one. One metre
 * for rounding. */
static void stretch_set(stretch *s, int first)
{
    int i, k;

    s->reach = VRX_ONE;
    for (k = 0; k < 3; k++) {
        fx32 lo = g_edges[first * 6 + k], hi = lo;

        for (i = 0; i < 2 * (STRETCH + 1); i++) {
            fx32 v = g_edges[(first + i / 2) % g_count * 6 + i % 2 * 3 + k];

            lo = v < lo ? v : lo;
            hi = v > hi ? v : hi;
        }
        s->at[k] = lo + (hi - lo) / 2;
        s->reach += (hi - lo) / 2;
    }
}

int vrx_road_quads_init(void)
{
    const vrx_track *trk = vrx_track_get();
    const vrx_track_segment *segs = vrx_track_segments();
    int i;

    g_count = 0;
    if (trk == NULL || segs == NULL ||
        vrx_track_mesh_build(segs, trk->header.segment_count, g_edges) == 0) {
        return 0;
    }
    g_count = trk->header.segment_count;
    {
        int64_t lap = 0;

        for (i = 0; i < g_count; i++) {
            const fx32 *a = segs[i].center;
            const fx32 *b = segs[(i + 1) % g_count].center;
            fx_vec3 d = { fx32_sub(b[0], a[0]), 0, fx32_sub(b[2], a[2]) };
            lap += fx_vec3_len(d);
        }
        /* lap / count < 0.9 m */
        g_unit = lap * 10 < (int64_t)g_count * 9 * 65536 ? 2 : 1;
    }
    for (i = 0; i < g_count; i++) {
        const vrx_color color = vrx_surface_color(segs[i].surface_type);

        g_colors[i] = (uint8_t)color;
    }
    g_colors[trk->checkpoints[0]] = VRX_COLOR_START_LINE;
    for (i = 0; i < g_count; i += STRETCH) {
        stretch_set(&g_stretch[i / STRETCH], i);
    }
    {
        const vrx_raised *r = vrx_raised_get();

        g_raised_first = r != NULL ? r->first_segment : 0;
        g_raised_count = r != NULL ? r->count * VRX_RAISED_SEGMENTS : 0;
    }
    return 1;
}

/* No corner of the stretch is in view: all behind the camera, or all to one
 * side of the 90 degrees across. */
static int stretch_outside(const vrx_view *view, const stretch *s)
{
    fx32 x = s->at[0] - view->pos[0];
    fx32 y = s->at[1] - view->pos[1];
    fx32 z = s->at[2] - view->pos[2];
    fx32 ahead = (fx32)(((int64_t)x * view->sin_yaw +
                         (int64_t)z * view->cos_yaw) >> 16);
    fx32 side = (fx32)(((int64_t)x * view->cos_yaw -
                        (int64_t)z * view->sin_yaw) >> 16);
    fx32 depth = (fx32)(((int64_t)y * view->sin_pitch +
                         (int64_t)ahead * view->cos_pitch) >> 16) + s->reach;

    side = side < 0 ? -side : side;
    if (view->zoom > 0 && view->zoom < VRX_ONE) {
        return depth < 0; /* sees more than 90 degrees */
    }
    return depth < 0 || side - s->reach > depth;
}

static void edges_at(const vrx_view *view, int segment, edge_pair *out)
{
    const fx32 *p = &g_edges[segment * 6];

    vrx_view_point(view, p[0], p[1], p[2], &out->left);
    vrx_view_point(view, p[3], p[4], p[5], &out->right);
}

/* Segments first .. first + length - 1 between two known edge pairs. */
static void add_block(vrx_quad_list *list, const vrx_view *view, int first,
                      int length, const edge_pair *from, const edge_pair *to)
{
    int color = g_colors[first];
    int i, mixed = 0;

    for (i = 1; i < length; i++) {
        mixed |= g_colors[first + i] ^ color;
    }
    if (mixed) {
        /* Start line or a change of surface inside: one by one. */
        edge_pair a = *from, b;

        for (i = 0; i < length; i++, a = b) {
            edges_at(view, wrap(first + i + 1), &b);
            vrx_quad_add(list, &a.left, &a.right, &b.right, &b.left,
                         (vrx_color)g_colors[first + i]);
        }
    } else {
        vrx_quad_add(list, &from->left, &from->right, &to->right, &to->left,
                     (vrx_color)color);
    }
    if (g_marks_here) {
        vrx_road_marks_range(list, view, first, length);
    }
}

static int is_raised(int segment)
{
    int k = segment - g_raised_first;

    return (k < 0 ? k + g_count : k) < g_raised_count;
}

/* A piece of `length` segments from `first`. Longer than a raised block
 * (g_unit 2) it is cut into raised-block lengths where it meets the raised
 * stretch, which vrx_object_quads draws itself. */
static void add_piece(vrx_quad_list *list, const vrx_view *view, int first,
                      int length, const edge_pair *from, const edge_pair *to)
{
    int k, any = 0;

    if (length > VRX_RAISED_SEGMENTS && g_raised_count > 0) {
        for (k = 0; k < length; k += VRX_RAISED_SEGMENTS) {
            any |= is_raised(wrap(first + k));
        }
    }
    if (!any) {
        if (!is_raised(first)) {
            add_block(list, view, first, length, from, to);
        }
        return;
    }
    {
        edge_pair a = *from, b;

        for (k = 0; k < length; k += VRX_RAISED_SEGMENTS, a = b) {
            if (k + VRX_RAISED_SEGMENTS >= length) {
                b = *to;
            } else {
                edges_at(view, wrap(first + k + VRX_RAISED_SEGMENTS), &b);
            }
            if (!is_raised(wrap(first + k))) {
                add_block(list, view, wrap(first + k), VRX_RAISED_SEGMENTS,
                          &a, &b);
            }
        }
    }
}

void vrx_road_quads_block(vrx_quad_list *list, const vrx_view *view,
                          int first,
                          const vrx_view_vertex *const barrier[2][2])
{
    edge_pair from, to;

    if (first < 0 || first + VRX_RAISED_SEGMENTS > g_count) {
        return;
    }
    edges_at(view, first, &from);
    edges_at(view, wrap(first + VRX_RAISED_SEGMENTS), &to);
    /* Marks only on a deck seen from above: from below it is a ceiling,
     * drawn after the cars under it. */
    g_marks_here = view->pos[1] >
                   g_edges[first * 6 + 1] / 2 + g_edges[first * 6 + 4] / 2;
    /* The mesh's first vertex is on the right (D-S5-20). */
    vrx_quad_add(list, &from.right, barrier[0][0], barrier[0][1], &to.right,
                 VRX_COLOR_ROAD + VRX_SURFACE_GRASS);
    vrx_quad_add(list, &from.left, barrier[1][0], barrier[1][1], &to.left,
                 VRX_COLOR_ROAD + VRX_SURFACE_GRASS);
    add_block(list, view, first, VRX_RAISED_SEGMENTS, &from, &to);
    g_marks_here = 0;
}

/* One way round from the far side of the circuit to the car: the piece last
 * drawn or left out, and the corners its near end has if it was drawn. */
typedef struct road_end {
    edge_pair at;
    int known;
} road_end;

void vrx_road_quads_add(vrx_quad_list *list, const vrx_view *view,
                        int near_segment)
{
    /* Blocks start at multiples of 4, so they do not change shape while the
     * car moves; the segment count is a multiple of 16. */
    int base = near_segment & ~(4 * g_unit - 1);
    int d = g_count / 2; /* distance from base, both ways */
    uint8_t outside[VRX_TRACK_MAX_SEGMENTS / STRETCH + 1];
    road_end ahead, behind;
    edge_pair next;
    int i;

    if (g_count == 0 || near_segment < 0 || near_segment >= g_count) {
        return;
    }
    for (i = 0; i < g_count; i += STRETCH) {
        outside[i / STRETCH] =
            (uint8_t)stretch_outside(view, &g_stretch[i / STRETCH]);
    }
    ahead.known = behind.known = 0;
    while (d > 0) {
        int step = g_unit * (d > VRX_ROAD_PAIRS * g_unit   ? 4
                             : d > VRX_ROAD_SINGLE * g_unit ? 2
                                                            : 1);
        int first;

        d -= step;
        first = wrap(base + d);
        /* A mark may start on a piece out of view and end in view. */
        if (outside[first / STRETCH] &&
            outside[wrap(first + step - 1) / STRETCH] &&
            !vrx_road_marks_in_window(first, step)) {
            ahead.known = 0;
        } else {
            if (!ahead.known) {
                edges_at(view, wrap(first + step), &ahead.at);
            }
            edges_at(view, first, &next);
            g_marks_here = 1;
            add_piece(list, view, first, step, &next, &ahead.at);
            g_marks_here = 0;
            ahead.at = next;
            ahead.known = 1;
        }

        first = wrap(base - d - step);
        if (outside[first / STRETCH] &&
            outside[wrap(first + step - 1) / STRETCH]) {
            behind.known = 0;
        } else {
            if (!behind.known) {
                edges_at(view, first, &behind.at);
            }
            edges_at(view, wrap(base - d), &next);
            add_piece(list, view, first, step, &behind.at, &next);
            behind.at = next;
            behind.known = 1;
        }
    }
    /* Behind the car the road comes nearer as the segments go up: marks
     * that start there go after all of it. */
    vrx_road_marks_tail(list, view, base);
}
