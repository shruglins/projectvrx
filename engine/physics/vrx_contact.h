#ifndef VRX_PHYSICS_VRX_CONTACT_H
#define VRX_PHYSICS_VRX_CONTACT_H

/* Car-to-car contact (S5-4, D-S5-17).
 *
 * Each car is three circles along its axis, turned by yaw only: they cover
 * the barrier outline (D-S3-34), nose tip +2.60 m to tail -1.90 m, half
 * width 0.85 m. The cars are pushed apart, half each, by the deepest
 * circle overlap, along the overlap-weighted mean normal, and get an equal
 * and opposite planar impulse (CoM velocity and yaw rate) at the
 * overlap-weighted mean contact point, the same per-unit-mass
 * form as the barrier (vrx_barrier.c). Every car has the same mass.
 * fx32 only, no I/O. */

#include "core/vrx_sim.h" /* vrx_vehicle_state */
#include "math/fx32.h"

#define VRX_CONTACT_CIRCLES     3
#define VRX_CONTACT_RADIUS      ((fx32)55706)  /* 0.85 m */
#define VRX_CONTACT_FRONT_Z     ((fx32)114688) /* +1.75 m */
#define VRX_CONTACT_MIDDLE_Z    ((fx32)22938)  /* +0.35 m */
#define VRX_CONTACT_REAR_Z      ((fx32)-68813) /* -1.05 m */
/* CoMs farther apart than this cannot touch. */
#define VRX_CONTACT_REACH       ((fx32)(6 * 65536))
/* Centres this far apart in height cannot touch (S5-7: bridge over a
 * tunnel). */
#define VRX_CONTACT_HEIGHT      ((fx32)(2 * 65536))
#define VRX_CONTACT_RESTITUTION ((fx32)13107)  /* 0.2 */
#define VRX_CONTACT_REST_SPEED  ((fx32)65536)  /* 1 m/s: none below */
#define VRX_CONTACT_FRICTION    ((fx32)6554)   /* 0.1 */

/* World XZ centre of circle i (0 = front) of a car. */
void vrx_contact_circle(const vrx_vehicle_state *v, int i, fx32 out[2]);

/* Resolve one pair. Returns 1 when they touched; otherwise both states are
 * left bit-identical. */
int vrx_contact_solve(vrx_vehicle_state *a, vrx_vehicle_state *b);

#endif /* VRX_PHYSICS_VRX_CONTACT_H */
