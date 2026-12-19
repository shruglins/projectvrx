/* Prototype 01 test circuit (S3b-7, D-S3-23) - control point table.
 * Stadium "0": two 120 m straights (x = 0 and x = -80, z in [-60, 60])
 * joined by two R = 40 m semicircular curves. 16 control points at
 * ~30 m spacing (45 deg steps on the curves, corners at the straight
 * ends); flat, no banking, all dry asphalt, constant width 12 m.
 *
 * cp0 = world origin on the right straight, cp1/cp_last symmetric
 * about it -> segment 0 center = (0,0,0), tangent +Z: the car
 * (spawned at the origin by vrx_sim_reset, yaw 0) starts on the
 * start/finish line facing the direction of travel.
 *
 * MEASURED (2026-12-18, Python probe of this exact table, uniform
 * closed Catmull-Rom 16 samples/span): 256 segments, lap 489.48 m,
 * center spacing 1.78-2.05 m, max heading change 4.49 deg/segment,
 * min curvature radius 22.75 m (straight->curve transitions), no
 * self-intersections. No boundary containment yet (D-S3-22).
 */

#include "world/track_circuit_v1.h"

/* metres -> Q16.16 */
#define FXM(m) ((fx32)((m) * 65536))

const vrx_track_cp vrx_track_circuit_v1[VRX_TRACK_CIRCUIT_V1_COUNT] = {
    /* pos (x, y, z) in m        width  bank  surface */
    /* right straight (x = 0), start/finish at cp0 */
    { { FXM(0),      FXM(0), FXM(0)    }, FXM(12), 0, VRX_SURFACE_DRY_ASPHALT },
    { { FXM(0),      FXM(0), FXM(30)   }, FXM(12), 0, VRX_SURFACE_DRY_ASPHALT },
    { { FXM(0),      FXM(0), FXM(60)   }, FXM(12), 0, VRX_SURFACE_DRY_ASPHALT },
    /* top curve: center (-40, 60), R = 40, 45 deg steps */
    { { FXM(-11.72), FXM(0), FXM(88.28) }, FXM(12), 0, VRX_SURFACE_DRY_ASPHALT },
    { { FXM(-40),    FXM(0), FXM(100)   }, FXM(12), 0, VRX_SURFACE_DRY_ASPHALT },
    { { FXM(-68.28), FXM(0), FXM(88.28) }, FXM(12), 0, VRX_SURFACE_DRY_ASPHALT },
    /* left straight (x = -80), driving -Z */
    { { FXM(-80),    FXM(0), FXM(60)   }, FXM(12), 0, VRX_SURFACE_DRY_ASPHALT },
    { { FXM(-80),    FXM(0), FXM(30)   }, FXM(12), 0, VRX_SURFACE_DRY_ASPHALT },
    { { FXM(-80),    FXM(0), FXM(0)    }, FXM(12), 0, VRX_SURFACE_DRY_ASPHALT },
    { { FXM(-80),    FXM(0), FXM(-30)  }, FXM(12), 0, VRX_SURFACE_DRY_ASPHALT },
    { { FXM(-80),    FXM(0), FXM(-60)  }, FXM(12), 0, VRX_SURFACE_DRY_ASPHALT },
    /* bottom curve: center (-40, -60), R = 40, 45 deg steps */
    { { FXM(-68.28), FXM(0), FXM(-88.28) }, FXM(12), 0, VRX_SURFACE_DRY_ASPHALT },
    { { FXM(-40),    FXM(0), FXM(-100)  }, FXM(12), 0, VRX_SURFACE_DRY_ASPHALT },
    { { FXM(-11.72), FXM(0), FXM(-88.28) }, FXM(12), 0, VRX_SURFACE_DRY_ASPHALT },
    /* right straight back to the start */
    { { FXM(0),      FXM(0), FXM(-60)  }, FXM(12), 0, VRX_SURFACE_DRY_ASPHALT },
    { { FXM(0),      FXM(0), FXM(-30)  }, FXM(12), 0, VRX_SURFACE_DRY_ASPHALT },
};