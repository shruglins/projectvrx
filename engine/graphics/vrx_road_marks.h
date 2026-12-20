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
 * PC lifts each layer a little above the road (vrx_render.c). Circuits with
 * relief get no marks (see vrx_road_marks_init). */

#include <stdint.h>

#include "graphics/vrx_quads.h"
#include "math/fx32.h"

#define VRX_ROAD_MARKS_MAX 576 /* the test circuit has 520 */

/* Corners are shared where marks meet (line pieces, patches). */
#define VRX_ROAD_MARKS_MAX_POINTS (VRX_ROAD_MARKS_MAX * 3)

/* On the Saturn, marks from this many segments behind the car to this many
 * ahead are drawn (about 4 m and 90 m on the test circuit); dashes to
 * VRX_ROAD_MARKS_AHEAD_DASH (60 m) and skid marks to
 * VRX_ROAD_MARKS_AHEAD_SKID (45 m) only. Further on they are about a pixel
 * wide, and each corner costs about 10 us. */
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

/* Build the marks of the current track singleton when `enabled` (the
 * circuit's road_marks flag) and the track is flat; otherwise clear them.
 * Call after every vrx_circuit_load. Returns the number of marks. */
int vrx_road_marks_init(int enabled);

/* The marks built by the last vrx_road_marks_init, in draw order. */
int vrx_road_marks_count(void);
const vrx_road_mark *vrx_road_marks(void);

/* World position (m, x y z) of corner `index` of a mark. */
const fx32 *vrx_road_marks_point(int index);

/* 1 for the coarse copy of a line piece in a curve, drawn only far from the
 * car on the Saturn. The PC, which draws every mark, skips these. */
int vrx_road_marks_far_only(int index);

/* Append the marks near the car (Saturn). Call right after
 * vrx_road_quads_add. */
void vrx_road_marks_quads_add(vrx_quad_list *list, const vrx_view *view,
                              int near_segment);

#endif /* VRX_GRAPHICS_VRX_ROAD_MARKS_H */
