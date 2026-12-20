#ifndef VRX_AI_VRX_LINE_H
#define VRX_AI_VRX_LINE_H

/* Racing line and overtaking line (S5-2, D-S5-2, D-S5-15).
 *
 * Generated once from the track singleton's segments after vrx_track_init,
 * never stored in the track (D-S3-12). Per segment and per line: a sideways
 * offset from the centreline (+ = right, the vrx_track_detect sign) and a
 * target speed. One circuit at a time, so the result is a static singleton
 * like the track (D-S3-16).
 *
 * fx32 and integers only (no float, no libm), no heap, no I/O, fixed loop
 * order: the same track gives the same lines on every platform. */

#include <stdint.h>

#include "math/fx32.h"

#define VRX_LINE_RACING   0
#define VRX_LINE_OVERTAKE 1
#define VRX_LINE_COUNT    2

/* Starting values, to be tuned by driving (D-S5-15). */
#define VRX_LINE_A_LAT    ((fx32)524288)  /* 8.0 m/s^2 cornering */
#define VRX_LINE_A_BRAKE  ((fx32)458752)  /* 7.0 m/s^2 braking */
#define VRX_LINE_V_TOP    ((fx32)(38 * 65536)) /* m/s */
#define VRX_LINE_EDGE     ((fx32)98304)   /* 1.5 m kept from the road edge */
#define VRX_LINE_SHIFT    ((fx32)229376)  /* 3.5 m overtaking shift */
#define VRX_LINE_COARSE   4    /* racing line solved on every 4th segment */
#define VRX_LINE_SWEEPS   400  /* smoothing sweeps over the coarse points */
#define VRX_LINE_AVERAGE  15   /* overtaking line: +-15 segment average */
#define VRX_LINE_SPAN     4    /* curvature over +-4 segments, then the
                                * lowest speed within +-4 */

/* Generate both lines for the current track. Returns the segment count, or
 * 0 without a track (the lines are then empty and every query returns 0). */
uint16_t vrx_line_init(void);

/* Segments covered by the lines (0 = none). */
uint16_t vrx_line_count(void);

/* Sideways offset (m) and target speed (m/s) of `line` at segment `seg`
 * (wrapped into range). */
fx32 vrx_line_offset(int line, int seg);
fx32 vrx_line_speed(int line, int seg);

/* Mean distance between segment centres (m); 0 without lines. */
fx32 vrx_line_segment_length(void);

/* Unit right vector of segment `seg` in the XZ plane. */
void vrx_line_right(int seg, fx32 out[2]);

/* World XZ point of `line` at segment `seg`, with an extra sideways
 * `offset` blend: blend 0 = racing line, VRX_ONE = overtaking line. */
void vrx_line_point(int seg, fx32 blend, fx32 out[2]);

/* Square root of a non-negative fx32 (round down); 0 for x <= 0. */
fx32 vrx_line_sqrt(fx32 x);

#endif /* VRX_AI_VRX_LINE_H */
