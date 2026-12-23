/* Road quads (S4-5). See vrx_road_quads.h. */

#include "graphics/vrx_road_quads.h"

#include <stddef.h>
#include <string.h>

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
#define WIDE_STRIPS ((fx32)(22 * 65536)) /* depth */
#define VERGE_REACH ((fx32)(6 * 65536)) /* road edge to barrier, about */
typedef struct night_row {
    int segment;
    vrx_view_vertex at[STRIPS + 1]; /* left to right */
    vrx_view_vertex verge[2];       /* at the barrier, left and right */
    int placed;                     /* bits: verge[] is projected */
} night_row;
#define ROWS 4 /* the last ones: pieces next to each other share a row */
static night_row g_rows[ROWS];
static int g_next_row;
static int g_verges; /* 0 on the raised road: vrx_road_quads_block's */

static inline fx32 mul2(fx32 a, fx32 b, fx32 c, fx32 d)
{
    return (fx32)(((int64_t)a * b + (int64_t)c * d) >> 16);
}

/* The road in stretches of 16 segments, each inside a ball: one that is
 * outside the picture is skipped whole, which is most of the circuit. */
#define CHUNK VRX_ROAD_CHUNK
#define CHUNK_MARGIN ((fx32)(8 * 65536)) /* marks reach beyond their piece */
typedef struct chunk {
    fx32 x, y, z, r;
} chunk;
static chunk g_chunks[VRX_TRACK_MAX_SEGMENTS / CHUNK];
static uint8_t g_chunk_seen[VRX_TRACK_MAX_SEGMENTS / CHUNK];
static vrx_view g_look_view; /* what g_chunk_seen is for */
static fx32 g_look_far = -1;

static void chunks_build(void)
{
    int i, k, m;

    for (i = 0; i < g_count / CHUNK; i++) {
        fx32 lo[3], hi[3], wide = 0;
        fx_vec3 d;

        for (k = 0; k <= CHUNK; k++) {
            const fx32 *p = &g_edges[(i * CHUNK + k) % g_count * 6];

            for (m = 0; m < 6; m++) {
                if ((k == 0 && m < 3) || p[m] < lo[m % 3]) {
                    lo[m % 3] = p[m];
                }
                if ((k == 0 && m < 3) || p[m] > hi[m % 3]) {
                    hi[m % 3] = p[m];
                }
            }
        }
        g_chunks[i].x = lo[0] + (hi[0] - lo[0]) / 2;
        g_chunks[i].y = lo[1] + (hi[1] - lo[1]) / 2;
        g_chunks[i].z = lo[2] + (hi[2] - lo[2]) / 2;
        d.x = (hi[0] - lo[0]) / 2;
        d.y = (hi[1] - lo[1]) / 2;
        d.z = (hi[2] - lo[2]) / 2;
        g_chunks[i].r = fx_vec3_len(d) + CHUNK_MARGIN;
        for (k = 0; k <= CHUNK; k++) { /* the barrier is outside the road */
            fx32 out = vrx_track_segments()[(i * CHUNK + k) % g_count].barrier;

            wide = out > wide ? out : wide;
        }
        g_chunks[i].r += wide;
    }
}

/* Which stretches can be in the picture? Outside one plane of the view with
 * every point means that no quad of it would be drawn. */
static void chunks_look(const vrx_view *view)
{
    fx32 far = vrx_night_far();
    int i;

    far = far < INT32_MAX / 2 ? 2 * far : INT32_MAX;
    if (far == g_look_far && memcmp(view, &g_look_view, sizeof *view) == 0) {
        return;
    }
    g_look_far = far;
    g_look_view = *view;
    for (i = 0; i < g_count / CHUNK; i++) {
        const chunk *c = &g_chunks[i];
        fx32 x = c->x - view->pos[0], y = c->y - view->pos[1];
        fx32 z = c->z - view->pos[2];
        fx32 ahead = mul2(x, view->sin_yaw, z, view->cos_yaw);
        fx32 depth = mul2(y, view->sin_pitch, ahead, view->cos_pitch);
        fx32 r = c->r, side;

        g_chunk_seen[i] = 0;
        if (depth < -r || depth - r > far) {
            continue;
        }
        side = mul2(x, view->zoom_cos_yaw, z, -view->zoom_sin_yaw);
        side = side < 0 ? -side : side;
        if (view->zoom > 0) {
            side -= fx32_mul(r, view->zoom);
        } else {
            side -= r;
        }
        g_chunk_seen[i] = side <= depth + r;
    }
}

const uint8_t *vrx_road_quads_seen(const vrx_view *view)
{
    chunks_look(view);
    return g_chunk_seen;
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
    chunks_build();
    g_look_far = -1;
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
}

static night_row *row_at(int segment, const edge_pair *edges)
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
        vrx_view_project(&row->at[i]);
    }
    beyond = s->width > 0 ? fx32_div(s->barrier, s->width) : 0;
    between(&edges->left, &edges->right, -beyond, &row->verge[0]);
    between(&edges->left, &edges->right, VRX_ONE + beyond, &row->verge[1]);
    row->placed = 0;
    row->verge[0].light = row->verge[1].light = VRX_LIGHT_UNKNOWN;
    return row;
}

/* The grass on one side (0 left, 1 right), if any light falls on it: without
 * it looks like the ground behind it. */
static void add_verge(vrx_quad_list *list, night_row *a, night_row *b,
                      int side)
{
    night_row *row[2];
    int in = side ? STRIPS : 0, i;

    if ((vrx_view_light(list, &a->at[in]) | vrx_view_light(list, &b->at[in]) |
         vrx_view_light(list, &a->verge[side]) |
         vrx_view_light(list, &b->verge[side])) == 0) {
        return;
    }
    row[0] = a;
    row[1] = b;
    for (i = 0; i < 2; i++) {
        if (!(row[i]->placed & (1 << side))) {
            uint16_t light = row[i]->verge[side].light;

            vrx_view_project(&row[i]->verge[side]);
            row[i]->verge[side].light = light;
            row[i]->placed |= 1 << side;
        }
    }
    vrx_quad_add(list, &a->verge[side], &a->at[in], &b->at[in],
                 &b->verge[side], VRX_COLOR_GROUND);
}

/* One piece in light; 0 when there is none near it. */
static int lit_piece(vrx_quad_list *list, int first, int length,
                     const edge_pair *from, const edge_pair *to,
                     vrx_color color)
{
    night_row *a, *b;
    int i, step;

    if (from->left.code & from->right.code & to->left.code & to->right.code &
        (VRX_CODE_NEAR | VRX_CODE_BELOW)) {
        return 1; /* behind or under the camera, the grass too */
    }

    if (!vrx_night_reach_quad(list, &from->left, &from->right, &to->left,
                              &to->right, VERGE_REACH) ||
        !vrx_night_near(list->lights,
                        (from->left.x >> 2) + (from->right.x >> 2) +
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
        add_verge(list, a, b, 0);
        add_verge(list, a, b, 1);
    }
    /* Two strips are enough further away. */
    step = from->left.z > WIDE_STRIPS && to->left.z > WIDE_STRIPS ? 2 : 1;
    for (i = 0; i < STRIPS; i += step) {
        vrx_quad_add(list, &a->at[i], &a->at[i + step], &b->at[i + step],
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
    int have_ahead = 0, have_behind = 0; /* known at the current d */
    int i;

    for (i = 0; i < ROWS; i++) {
        g_rows[i].segment = -1;
    }
    if (g_count == 0 || near_segment < 0 || near_segment >= g_count) {
        return;
    }
    g_verges = 1;
    chunks_look(view);
    while (d > 0) {
        /* At night pairs all the way: every row of corners costs light, and
         * the bends are as round in the dark. */
        int step = g_unit * (d > VRX_ROAD_PAIRS * g_unit ? 4
                             : d > VRX_ROAD_SINGLE * g_unit || vrx_night_on
                                 ? 2
                                 : 1);
        int first;

        d -= step;
        first = wrap(base + d);
        if (g_chunk_seen[first / CHUNK]) {
            if (!have_ahead) {
                edges_at(view, wrap(first + step), &ahead);
            }
            edges_at(view, first, &next);
            g_marks_here = 1;
            add_piece(list, view, first, step, &next, &ahead);
            g_marks_here = 0;
            ahead = next;
            have_ahead = 1;
        } else {
            have_ahead = 0;
        }

        first = wrap(base - d - step);
        if (g_chunk_seen[first / CHUNK]) {
            if (!have_behind) {
                edges_at(view, first, &behind);
            }
            edges_at(view, wrap(base - d), &next);
            add_piece(list, view, first, step, &behind, &next);
            behind = next;
            have_behind = 1;
        } else {
            have_behind = 0;
        }
    }
    vrx_night_reach_all(list);
    /* Behind the car the road comes nearer as the segments go up: marks
     * that start there go after all of it. */
    vrx_road_marks_tail(list, view, base);
    g_verges = 0;
}
