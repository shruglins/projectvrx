#ifndef VRX_GRAPHICS_VRX_ROAD_MARKS_H
#define VRX_GRAPHICS_VRX_ROAD_MARKS_H

/* Paint on the asphalt (owner task 2026-12-20, D-MARK-1): white edge lines,
 * a dashed centre line, skid marks in random directions before, in and
 * after each curve, and patches of a lighter or darker grey. Looks only:
 * the physics never reads them. Flat quads lying on the road, built once
 * per circuit from the track singleton, the same on every backend.
 *
 * Draw order: patches (layer 0), then lines (1), then skid marks (2). On a
 * flat circuit no two pieces of road cover each other on the screen, so the
 * Saturn draws every mark after the whole road and before the objects; the
 * PC lifts each layer a little above the road (vrx_render.c).
 *
 * Off-road circuits (D-OFFM-1) get their own set: tyre ruts along a racing
 * line, slide marks where curves start and end, kerbs inside banked curves,
 * packed light dirt on the tops of whoops, mounds and jump lips, landing
 * scuffs after jumps, loose stones on gravel, and a concrete deck with edge
 * lines and joints on a bridge. They have relief, so on the Saturn a mark is
 * drawn right after the piece of road it starts on (vrx_road_quads calls
 * vrx_road_marks_range), and a nearer hill drawn later covers it. Marks are
 * cut into pieces that stay on the road (within a few cm) over bumps and
 * curves.
 *
 * Asphalt circuits with relief (Maple Valley, Trial Mountain, D-ASP-2) get
 * the asphalt set, sized in metres instead of segments, plus the bridge
 * deck, and are drawn the off-road way. */

#include <stdint.h>

#include "graphics/vrx_quads.h"
#include "math/fx32.h"

#include "world/vrx_track.h"

#define VRX_ROAD_MARKS_MAX 800 /* test circuit 472, Sidewinder 595,
                                * Maple Valley 757, Trial Mountain 697 */

/* Corners are shared where marks meet (line pieces, patches). */
#define VRX_ROAD_MARKS_MAX_POINTS (VRX_ROAD_MARKS_MAX * 3)

/* On the Saturn, marks from this many segments behind the car to this many
 * ahead are drawn (about 4 m and 90 m on the test circuit); dashes to
 * VRX_ROAD_MARKS_AHEAD_DASH (60 m) and skid marks to
 * VRX_ROAD_MARKS_AHEAD_SKID (45 m) only. Further on they are about a pixel
 * wide, and each corner costs about 10 us. */
/* On the Saturn, normally the marks ahead of the given segment; with `on`
 * as far behind it as well, for views that do not look along the lap: the
 * look-back and the replay cameras (D-CRR-11). */
void vrx_road_marks_both_ways(int on);

#define VRX_ROAD_MARKS_BEHIND     2
#define VRX_ROAD_MARKS_AHEAD      48
#define VRX_ROAD_MARKS_AHEAD_DASH 32
#define VRX_ROAD_MARKS_AHEAD_SKID 24

typedef struct vrx_road_mark {
    uint16_t v[4];    /* corners in order around the quad
                       * (vrx_road_marks_point) */
    fx32 centre[2];   /* x, z, m: middle of the corners */
    fx32 radius;      /* m: no corner is further from the centre */
    uint16_t segment; /* where it starts along the road */
    uint8_t span;     /* segments it covers along the road, rounded up */
    uint8_t color;    /* vrx_color */
    uint8_t layer;    /* 0 patch, 1 line, 2 skid mark */
    uint8_t lod;      /* private to vrx_road_marks.c */
    uint8_t reach;    /* Saturn: drawn up to this many segments ahead */
} vrx_road_mark;

/* Kinds of marks (vrx_circuit.road_marks). */
enum {
    VRX_ROAD_MARKS_NONE = 0,
    VRX_ROAD_MARKS_ASPHALT = 1,
    VRX_ROAD_MARKS_OFFROAD = 2
};

/* Build the marks of the current track singleton of the given kind, using
 * the circuit's terrain features (may be NULL). Call after every vrx_circuit_load (the scenery must be placed: a
 * bridge is found through vrx_raised). Returns the number of marks. */
int vrx_road_marks_init_circuit(int kind, const vrx_track_feature *features,
                                int feature_count);

/* The same without features (0 = none, 1 = asphalt, 2 = off-road). */
int vrx_road_marks_init(int kind);

/* The marks built by the last vrx_road_marks_init, in draw order. */
int vrx_road_marks_count(void);
const vrx_road_mark *vrx_road_marks(void);

/* World position (m, x y z) of corner `index` of a mark. */
const fx32 *vrx_road_marks_point(int index);

/* 1 for the coarse copy of a line piece in a curve, drawn only far from the
 * car on the Saturn. The PC, which draws every mark, skips these. */
int vrx_road_marks_far_only(int index);

/* Append the marks near the car (Saturn, asphalt marks). Call right after
 * vrx_road_quads_add. Does nothing for off-road marks. */
void vrx_road_marks_quads_add(vrx_quad_list *list, const vrx_view *view,
                              int near_segment);

/* Can vrx_road_marks_range draw anything for these segments? */
int vrx_road_marks_in_window(int first, int length);

/* Off-road marks on the Saturn, drawn with the road. Call
 * vrx_road_marks_begin before vrx_road_quads_add with the segment the
 * window of marks starts from (-1: none this picture); the road then calls
 * vrx_road_marks_range for each piece ahead of the car, far to near, and
 * vrx_road_marks_tail once at the end for the marks that start behind it. */
void vrx_road_marks_begin(int window_segment);
int vrx_road_marks_with_road(void);
void vrx_road_marks_range(vrx_quad_list *list, const vrx_view *view,
                          int first, int length);
void vrx_road_marks_tail(vrx_quad_list *list, const vrx_view *view,
                         int base);

#endif /* VRX_GRAPHICS_VRX_ROAD_MARKS_H */
