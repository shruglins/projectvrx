/* Provisional test circuit (S3b-2) - control point table.
 * See track_circuit_v1.h: PROVISIONAL, replaced by the final Prototype
 * 01 circuit in S3b-7. 16 points on an ellipse (a = 240 m, b = 150 m)
 * at 22.5 degree steps, rounded to integer metres; flat (elevation 0),
 * no banking, all dry asphalt; widths vary 10-14 m to exercise the
 * width interpolation path. Closed loop: last point connects to first.
 */

#include "world/track_circuit_v1.h"

/* metres -> Q16.16 */
#define FXM(m) ((fx32)((m) * 65536))

const vrx_track_cp vrx_track_circuit_v1[VRX_TRACK_CIRCUIT_V1_COUNT] = {
    /* pos (x, y, z) in m        width  bank  surface */
    { { FXM(240), FXM(0), FXM(0) },    FXM(12), 0, VRX_SURFACE_DRY_ASPHALT },
    { { FXM(222), FXM(0), FXM(57) },   FXM(12), 0, VRX_SURFACE_DRY_ASPHALT },
    { { FXM(170), FXM(0), FXM(106) },  FXM(14), 0, VRX_SURFACE_DRY_ASPHALT },
    { { FXM(92),  FXM(0), FXM(139) },  FXM(14), 0, VRX_SURFACE_DRY_ASPHALT },
    { { FXM(0),   FXM(0), FXM(150) },  FXM(14), 0, VRX_SURFACE_DRY_ASPHALT },
    { { FXM(-92),  FXM(0), FXM(139) }, FXM(12), 0, VRX_SURFACE_DRY_ASPHALT },
    { { FXM(-170), FXM(0), FXM(106) }, FXM(12), 0, VRX_SURFACE_DRY_ASPHALT },
    { { FXM(-222), FXM(0), FXM(57) },  FXM(10), 0, VRX_SURFACE_DRY_ASPHALT },
    { { FXM(-240), FXM(0), FXM(0) },   FXM(10), 0, VRX_SURFACE_DRY_ASPHALT },
    { { FXM(-222), FXM(0), FXM(-57) }, FXM(10), 0, VRX_SURFACE_DRY_ASPHALT },
    { { FXM(-170), FXM(0), FXM(-106) }, FXM(12), 0, VRX_SURFACE_DRY_ASPHALT },
    { { FXM(-92),  FXM(0), FXM(-139) }, FXM(12), 0, VRX_SURFACE_DRY_ASPHALT },
    { { FXM(0),    FXM(0), FXM(-150) }, FXM(14), 0, VRX_SURFACE_DRY_ASPHALT },
    { { FXM(92),   FXM(0), FXM(-139) }, FXM(14), 0, VRX_SURFACE_DRY_ASPHALT },
    { { FXM(170),  FXM(0), FXM(-106) }, FXM(12), 0, VRX_SURFACE_DRY_ASPHALT },
    { { FXM(222),  FXM(0), FXM(-57) },  FXM(12), 0, VRX_SURFACE_DRY_ASPHALT },
};