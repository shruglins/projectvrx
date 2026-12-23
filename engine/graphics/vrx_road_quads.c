/* Road quads (S4-5). See vrx_road_quads.h. */

#include "graphics/vrx_road_quads.h"

#include <stddef.h>

#include "graphics/vrx_night.h"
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
static int g_raised_first, g_raised_count; /* segments */
/* Segments per road piece near the car: 2 where segments are shorter than
 * 0.9 m (the Sidewinder, D-SW-7), so pieces are as long as on the older
 * circuits; 1 there. */
static int g_unit;
/* Off-road marks go right after the road piece they start on (D-OFFM-1):
 * set while pieces ahead of the car are drawn. */
static int g_marks_here;

/* At night a road piece near a light is cut along the road, so that the
 * light has a shape on it (D-NGT-3), and the grass beside it is drawn too:
 * the ground of the Saturn is one colour. */
#define STRIPS 4
typedef struct night_row {
    int segment;
    vrx_view_vertex at[STRIPS + 1]; /* left to right */
    vrx_view_vertex verge[2];       /* at the barrier, left and right */
} night_row;
#define ROWS 4 /* the last ones: pieces next to each other share a row */
static night_row g_rows[ROWS];
static int g_next_row;
static int g_verges; /* 0 on the raised road: vrx_road_quads_block's */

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
    {
        const vrx_raised *r = vrx_raised_get();

        g_raised_first = r != NULL ? r->first_segment : 0;
        g_raised_count = r != NULL ? r->count * VRX_RAISED_SEGMENTS : 0;
    }
    return 1;
}

static int wrap(int i)
{
    return i >= g_count ? i - g_count : i < 0 ? i + g_count : i;
}

static void edges_at(const vrx_view *view, int segment, edge_pair *out)
{
    const fx32 *p = &g_edges[segment * 6];

    vrx_view_point(view, p[0], p[1], p[2], &out->left);
    vrx_view_point(view, p[3], p[4], p[5], &out->right);
}

/* a + (b - a) * q, in view space (Q16.16, q may be beyond 0..1). */
static void between(const vrx_view_vertex *a, const vrx_view_vertex *b,
                    fx32 q, vrx_view_vertex *out)
{
    out->x = a->x + fx32_mul(b->x - a->x, q);
    out->y = a->y + fx32_mul(b->y - a->y, q);
    out->z = a->z + fx32_mul(b->z - a->z, q);
    vrx_view_project(out);
}

static const night_row *row_at(int segment, const edge_pair *edges)
{
    const vrx_track_segment *s = &vrx_track_segments()[segment];
    fx32 beyond;
    night_row *row;
    int i;

    for (i = 0; i < ROWS; i++) {
        if (g_rows[i].segment == segment) {
            return &g_rows[i];
        }
    }
    row = &g_rows[g_next_row];
    g_next_row = (g_next_row + 1) % ROWS;
    row->segment = segment;
    row->at[0] = edges->left;
    row->at[STRIPS] = edges->right;
    for (i = 1; i < STRIPS; i++) {
        between(&edges->left, &edges->right, i * (VRX_ONE / STRIPS),
                &row->at[i]);
    }
    beyond = s->width > 0 ? fx32_div(s->barrier, s->width) : 0;
    between(&edges->left, &edges->right, -beyond, &row->verge[0]);
    between(&edges->left, &edges->right, VRX_ONE + beyond, &row->verge[1]);
    return row;
}

/* One piece in light; 0 when there is none near it. */
static int lit_piece(vrx_quad_list *list, int first, int length,
                     const edge_pair *from, const edge_pair *to,
                     vrx_color color)
{
    const night_row *a, *b;
    int i;

    if (!vrx_night_near((from->left.x >> 2) + (from->right.x >> 2) +
                            (to->left.x >> 2) + (to->right.x >> 2),
                        (from->left.y >> 2) + (from->right.y >> 2) +
                            (to->left.y >> 2) + (to->right.y >> 2),
                        (from->left.z >> 2) + (from->right.z >> 2) +
                            (to->left.z >> 2) + (to->right.z >> 2))) {
        return 0;
    }
    a = row_at(first, from);
    b = row_at(wrap(first + length), to);
    if (g_verges) {
        vrx_quad_add(list, &a->verge[0], &a->at[0], &b->at[0], &b->verge[0],
                     VRX_COLOR_GROUND);
        vrx_quad_add(list, &a->at[STRIPS], &a->verge[1], &b->verge[1],
                     &b->at[STRIPS], VRX_COLOR_GROUND);
    }
    for (i = 0; i < STRIPS; i++) {
        vrx_quad_add(list, &a->at[i], &a->at[i + 1], &b->at[i + 1],
                     &b->at[i], color);
    }
    return 1;
}

static void add_quad(vrx_quad_list *list, int first, int length,
                     const edge_pair *from, const edge_pair *to,
                     vrx_color color)
{
    if (!vrx_night_on || !lit_piece(list, first, length, from, to, color)) {
        vrx_quad_add(list, &from->left, &from->right, &to->right, &to->left,
                     color);
    }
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
            add_quad(list, wrap(first + i), 1, &a, &b,
                     (vrx_color)g_colors[first + i]);
        }
    } else {
        add_quad(list, first, length, from, to, (vrx_color)color);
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

void vrx_road_quads_add(vrx_quad_list *list, const vrx_view *view,
                        int near_segment)
{
    /* Blocks start at multiples of 4, so they do not change shape while the
     * car moves; the segment count is a multiple of 16. */
    int base = near_segment & ~(4 * g_unit - 1);
    int d = g_count / 2; /* distance from base, both ways */
    edge_pair ahead, behind, next;
    int i;

    for (i = 0; i < ROWS; i++) {
        g_rows[i].segment = -1;
    }
    if (g_count == 0 || near_segment < 0 || near_segment >= g_count) {
        return;
    }
    g_verges = 1;
    edges_at(view, wrap(base + d), &ahead);
    behind = ahead;
    while (d > 0) {
        int step = g_unit * (d > VRX_ROAD_PAIRS * g_unit   ? 4
                             : d > VRX_ROAD_SINGLE * g_unit ? 2
                                                            : 1);
        int first;

        d -= step;
        first = wrap(base + d);
        edges_at(view, first, &next);
        g_marks_here = 1;
        add_piece(list, view, first, step, &next, &ahead);
        g_marks_here = 0;
        ahead = next;

        edges_at(view, wrap(base - d), &next);
        first = wrap(base - d - step);
        add_piece(list, view, first, step, &behind, &next);
        behind = next;
    }
    /* Behind the car the road comes nearer as the segments go up: marks
     * that start there go after all of it. */
    vrx_road_marks_tail(list, view, base);
    g_verges = 0;
}
