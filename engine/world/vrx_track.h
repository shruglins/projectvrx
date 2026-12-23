#ifndef VRX_WORLD_VRX_TRACK_H
#define VRX_WORLD_VRX_TRACK_H

/* Track runtime format v1 (S3b-2; D-S3-12..16, docs/track_format.md).
 *
 * Two layers (D-S3-12): the editable source is a hand-written table of
 * closed-circuit spline control points (vrx_track_cp); the runtime
 * layer is a flat segment array generated at init by the uniform
 * closed Catmull-Rom sampler (D-S3-13, docs/track_format.md section 4).
 * v1 does no file I/O and no heap allocation: the generated track is a
 * static singleton (D-S3-16) - multiple tracks are out of scope for v1
 * (docs/track_format.md section 9).
 *
 * Conventions: fx32 = Q16.16 int32 (docs/fixed_point.md); angles are
 * 16-bit wrapping turn units; left-handed frame +X right / +Y up / +Z
 * forward (docs/coordinate_system.md). Track positions stay within
 * +-2000 m (format section 2).
 */

#include <stdint.h>

#include "math/fx32.h"

/* Surface enum - fixed order (spec section 9 / docs/track_format.md
 * section 6). The enum value IS the stored surface_type; the grip
 * multipliers live in vrx_surface_friction (engine constants, D-S3-12).
 */
typedef enum vrx_surface {
    VRX_SURFACE_DRY_ASPHALT = 0,
    VRX_SURFACE_WET_ASPHALT = 1,
    VRX_SURFACE_GRASS       = 2,
    VRX_SURFACE_GRAVEL      = 3,
    VRX_SURFACE_KERBS       = 4,
    VRX_SURFACE_DIRT        = 5, /* S5-8: packed dirt road (D-S5-23) */
    VRX_SURFACE_MUD         = 6, /* Sidewinder mud patch (D-SW-3) */
    VRX_SURFACE_COUNT       = 7
} vrx_surface;

/* Grip multipliers in the dry (Q16.16), docs/track_format.md section 6.
 * Defined in vrx_track.c; rain has its own (vrx_weather_grip). */
extern const fx32 vrx_surface_friction[VRX_SURFACE_COUNT];

/* Editable source layer: one control point of a closed-circuit spline
 * (docs/track_format.md section 2). The loop closes last -> first;
 * spans run between consecutive control points. */
typedef struct vrx_track_cp {
    fx32 pos[3];      /* m; point on the road centerline; elevation = pos[1] */
    fx32 width;       /* m; full road width at this point */
    fx_turn banking;  /* + = left edge raised (docs/track_format.md section 5) */
    uint16_t surface; /* vrx_surface index */
} vrx_track_cp;

/* Track magic 'VRXT' as a little-endian u32: on-disk/memory bytes read
 * 'V', 'R', 'X', 'T' in order (the struct layout is the future binary
 * layout, docs/track_format.md section 1). */
#define VRX_TRACK_MAGIC \
    ((uint32_t)'V' | ((uint32_t)'R' << 8) | \
     ((uint32_t)'X' << 16) | ((uint32_t)'T' << 24))

#define VRX_TRACK_VERSION ((uint16_t)1)

/* Spline sampling density (D-S3-13): 16 samples per control-point
 * span, uniform t = k/16, k = 0..15 (span endpoint excluded; the next
 * span starts at t = 0 of its own control point). */
#define VRX_TRACK_SAMPLES_PER_SPAN ((uint16_t)16)

/* Static-storage sizing (D-S3-16): 256 control points -> 4096 segments.
 * A ~30-point circuit needs ~480 segments; the caps leave headroom. A
 * platform with little memory sets a smaller value in its build (D-S4-9). */
#ifndef VRX_TRACK_MAX_CONTROL_POINTS
#define VRX_TRACK_MAX_CONTROL_POINTS ((uint16_t)256)
#endif
#define VRX_TRACK_MAX_SEGMENTS \
    ((uint16_t)(VRX_TRACK_MAX_CONTROL_POINTS * VRX_TRACK_SAMPLES_PER_SPAN))

/* Checkpoints stored in v1 (format section 3.3). Generation emits four,
 * evenly spaced by segment index, [0] = start/finish (D-S3-39); authored
 * ones arrive with the editor/binary layer (backlog). */
#define VRX_TRACK_MAX_CHECKPOINTS ((uint16_t)8)
#define VRX_TRACK_GENERATED_CHECKPOINTS ((uint16_t)4)

/* Track header (docs/track_format.md section 3.1). */
typedef struct vrx_track_header {
    uint32_t magic;            /* VRX_TRACK_MAGIC */
    uint16_t version;          /* VRX_TRACK_VERSION */
    uint16_t segment_count;    /* closed loop: last segment connects to first */
    uint16_t checkpoint_count;
} vrx_track_header;

/* Road segment (docs/track_format.md section 3.2; spec section 9 field
 * set). Generated data - the renderer (S3b-3), physics queries and
 * future AI all read these and cannot disagree with the visuals. */
typedef struct vrx_track_segment {
    fx32 center[3];       /* m; road centerline point */
    fx32 tangent[3];      /* unit forward direction (normalized spline derivative) */
    fx32 width;           /* m; full width; edges at center +- right * width/2 */
    fx_turn banking;      /* + = left edge raised (banks into a right turn) */
    fx32 elevation;       /* m; terrain height under center; v1 = 0 (flat) */
    fx32 friction;        /* Q16.16 effective grip multiplier, from the surface table */
    fx32 roughness;       /* m, bump amplitude of the road surface
                             (S5-7, D-S5-21); 0 = smooth */
    uint16_t surface_type; /* vrx_surface index */
    fx32 barrier;         /* m from the road edge to the barrier (S5-7,
                             D-S5-21); VRX_TRACK_BARRIER_MARGIN unless the
                             circuit narrows it (bridge, tunnel) */
} vrx_track_segment;

/* Generated track (format sections 3.1/3.3). The segment array lives
 * in a static array inside vrx_track.c (D-S3-16); expose it via
 * vrx_track_segments(). */
typedef struct vrx_track {
    vrx_track_header header;
    uint16_t checkpoints[VRX_TRACK_MAX_CHECKPOINTS]; /* sorted; [0] = start/finish */
} vrx_track;

/* Generate the v1 track from a closed control-point loop (format
 * section 2) using the uniform closed Catmull-Rom sampler (D-S3-13,
 * D-S3-15). No heap, no I/O; writes the static singleton.
 *
 * Rejections (return 0): cps NULL; cp_count < 3 or >
 * VRX_TRACK_MAX_CONTROL_POINTS; any position component outside
 * +-2000 m; width <= 0; surface >= VRX_SURFACE_COUNT; duplicate
 * consecutive points (the wrap pair (last, first) included).
 *
 * Returns the segment count (VRX_TRACK_SAMPLES_PER_SPAN * cp_count) on
 * success. */
uint16_t vrx_track_init(const vrx_track_cp *cps, uint16_t cp_count);

/* Optional per-control-point extras of a circuit (S5-7, D-S5-21), in a
 * table parallel to the control points so the v1 tables stay as they are.
 * Both interpolate linearly across a span, like the width.
 *   roughness: bump amplitude (m) of the road surface, >= 0.
 *   barrier:   distance (m) from the road edge to the barrier, > 0;
 *              0 = VRX_TRACK_BARRIER_MARGIN (9 m). */
typedef struct vrx_track_cp_ext {
    fx32 roughness;
    fx32 barrier;
} vrx_track_cp_ext;

/* vrx_track_init with the extras (ext NULL = all zero, which is exactly
 * vrx_track_init). Rejects a negative roughness or barrier as well. */
uint16_t vrx_track_init_ext(const vrx_track_cp *cps,
                            const vrx_track_cp_ext *ext, uint16_t cp_count);

/* Terrain features (Sidewinder circuit, D-SW-2): shapes added to the
 * height of the generated segments, finer than the control points allow.
 * A feature covers `length` segments from segment `start` (wrapping past
 * the last one); x runs 0..1 over them and the centre of each segment is
 * raised by
 *   MOUND:  height * (1 - cos 2 pi x) / 2            a smooth hump
 *   JUMP:   height * x / 0.75 up to x = 0.75, then
 *           height * (1 - x) / 0.25                   a kicker: a ramp
 *                                                     with a sharp lip
 *   WHOOPS: height * (1 - cos 2 pi count x) / 2       `count` humps
 * The road, the ground beside it, the tangents and everything that reads
 * the segments follow, so the physics and the picture agree. */
typedef enum vrx_track_feature_kind {
    VRX_FEATURE_MOUND = 0,
    VRX_FEATURE_JUMP = 1,
    VRX_FEATURE_WHOOPS = 2,
    VRX_FEATURE_KIND_COUNT = 3
} vrx_track_feature_kind;

typedef struct vrx_track_feature {
    uint16_t start;  /* first segment */
    uint16_t length; /* segments, >= 2 */
    fx32 height;     /* m, peak, > 0 */
    uint8_t kind;    /* vrx_track_feature_kind */
    uint8_t count;   /* humps (WHOOPS), >= 1 */
} vrx_track_feature;

/* vrx_track_init_ext plus terrain features (features NULL or
 * feature_count 0 = vrx_track_init_ext). Also rejects a feature that
 * starts past the last segment, is shorter than 2 or longer than the lap,
 * has a height <= 0 or above 8 m, an unknown kind or a count of 0. */
uint16_t vrx_track_init_features(const vrx_track_cp *cps,
                                 const vrx_track_cp_ext *ext,
                                 uint16_t cp_count,
                                 const vrx_track_feature *features,
                                 uint16_t feature_count);

/* The same circuit driven the other way round (D-REV-1): every segment stays
 * where it is, the lap still starts at control point 0, and the segments are
 * numbered the new way round. Each feature keeps its stretch of road and
 * faces the new way, so the ramp of a kicker still comes before its lip.
 * vrx_track_reversed tells which way the generated track goes. */
uint16_t vrx_track_init_reversed(const vrx_track_cp *cps,
                                 const vrx_track_cp_ext *ext,
                                 uint16_t cp_count,
                                 const vrx_track_feature *features,
                                 uint16_t feature_count);
int vrx_track_reversed(void);

/* Where a feature of the circuit's table starts on the generated track. */
uint16_t vrx_track_feature_start(const vrx_track_feature *f);

/* The segment that is number `segment` the forward way round. Any number;
 * the result is in range. */
int vrx_track_forward_segment(int segment);

/* Generated track (header + checkpoints); NULL until a successful
 * vrx_track_init. */
const vrx_track *vrx_track_get(void);

/* Generated segment array (header.segment_count entries); NULL until a
 * successful vrx_track_init. */
const vrx_track_segment *vrx_track_segments(void);

/* ---- Surface detection (S3b-4, D-S3-14/D-S3-19) ----------------------
 * Stateless nearest-segment query: the CALLER owns the window hint, so
 * nothing hidden is reset behind the caller's back (the sim keeps the
 * hint in vrx_sim_state, D-S3-20). Windowed search around `hint`
 * (+/- VRX_TRACK_DETECT_WINDOW segments, loop-wrapped); if the best
 * windowed candidate is farther than VRX_TRACK_DETECT_MARGIN metres
 * (stale hint - reset/teleport), all segments are rescanned. On-road
 * (|lateral_offset| <= width/2) -> the segment's surface_type; off-road
 * -> VRX_SURFACE_GRASS until shoulder surfaces exist (D-S3-14).
 * Deterministic: candidates in ascending index order, ties keep the
 * first. No heap, no I/O; fx32 outputs (int64 used only for distance
 * ranking - fx_vec3_len_sq saturates above ~32768 m^2). */

#define VRX_TRACK_DETECT_WINDOW ((int)8)
#define VRX_TRACK_DETECT_MARGIN ((fx32)(64 * 65536)) /* 64 m */

typedef struct vrx_track_hit {
    uint16_t segment;      /* nearest segment index (loop-wrapped) */
    fx32 lateral_offset;   /* m, signed lateral from the centerline
                              (+ = the mesh builder's "right" side) */
    uint16_t surface_type; /* on-road: segment surface_type; off-road:
                              VRX_SURFACE_GRASS (D-S3-14) */
    fx32 friction;         /* Q16.16 grip multiplier of surface_type
                              (vrx_surface_friction, D-S3-12) */
} vrx_track_hit;

/* Detect the track surface under `pos`. Returns 0 when the track is
 * uninitialised, pos/out NULL, or hint >= segment_count; otherwise 1
 * and *out is filled. hint < 0 means "no hint" = full scan. */
int vrx_track_detect(const fx32 pos[3], int hint, vrx_track_hit *out);

/* ---- Outer boundary (S3b-5, D-S3-34) --------------------------------
 * A barrier runs along both sides of the road, VRX_TRACK_BARRIER_MARGIN
 * beyond the road edge: the set of points whose XZ distance from the
 * centreline is width/2 + margin. Measuring distance (not the lateral
 * offset) keeps the line closed across the small gaps between segment
 * slabs on the outside of a curve. */

#define VRX_TRACK_BARRIER_MARGIN ((fx32)(9 * 65536)) /* 9 m */

typedef struct vrx_track_barrier_hit {
    uint16_t segment;   /* nearest segment index */
    fx32 distance;      /* m, XZ distance from the centreline */
    fx32 penetration;   /* m beyond the barrier; <= 0 = inside */
    fx32 normal[2];     /* unit XZ direction centreline -> pos (outward);
                           zero exactly on the centreline */
} vrx_track_barrier_hit;

/* Same hint rules and rejections as vrx_track_detect. The barrier is at
 * width/2 + the segment's barrier distance (S5-7: 9 m unless the circuit
 * narrows it). */
int vrx_track_barrier(const fx32 pos[3], int hint,
                      vrx_track_barrier_hit *out);

/* ---- Ground under a point (S5-7, D-S5-20/21) ------------------------
 * Height of the ground at a point's XZ position and its slope, on the
 * nearest segment found from `hint` (a narrow window: the caller passes
 * the car's own track_hint, so a road passing above or below at a
 * crossing is never picked).
 *   On the road: the centre height, linear between segment centres,
 *   tilted by the banking, plus the bumps of the segment's roughness.
 *   Beyond the road edge: the edge height, flat, out to the barrier.
 * A track with no height, banking or roughness anywhere answers 0 / 0
 * without searching, so flat circuits cost nothing and stay bit-identical
 * to the old ground plane at y = 0. Returns 0 (and height 0, slope 0)
 * without a track or with hint out of range. */

/* Bumps (D-S5-21): two ripple patterns, one across the road, one on a
 * diagonal, so the left and right wheels are hit at different times.
 * Peak height = roughness. */
#define VRX_TRACK_BUMP_WAVE_A   ((fx32)170394) /* 2.6 m along */
#define VRX_TRACK_BUMP_WAVE_LAT ((fx32)196608) /* 3.0 m across */
#define VRX_TRACK_BUMP_WAVE_B   ((fx32)268698) /* 4.1 m along */
#define VRX_TRACK_BUMP_WAVE_DIAG ((fx32)347341) /* 5.3 m across */

typedef struct vrx_track_ground {
    fx32 height;   /* m */
    fx32 slope[2]; /* dh/dx, dh/dz (m per m) */
    uint16_t segment;
} vrx_track_ground;

int vrx_track_ground_at(const fx32 pos[3], int hint, vrx_track_ground *out);

/* 1 when the generated track has any height, banking or roughness. */
int vrx_track_has_relief(void);

#endif /* VRX_WORLD_VRX_TRACK_H */