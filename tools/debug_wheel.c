#include <stdio.h>
#include <string.h>
#include "core/vrx_sim.h"
#include "physics/vrx_physics.h"
#include "math/fx_mat3.h"
#include "math/fx32.h"
#include "fp_ref.h"

static void show(const char *tag, vrx_vehicle_state *v, fx_mat3 R, int wheel)
{
    vrx_wheel_contact c = vrx_phys_wheel_solve(v, R, wheel, VRX_PHYS_GROUND_Y);
    fx_vec3 body_down = { VRX_ZERO, -VRX_ONE, VRX_ZERO };
    fx_vec3 d = fx_mat3_xform(R, body_down);
    printf("%s: down=(%.4f,%.4f,%.4f) in_contact=%d len=%.5f load=%.2f sat=%d\n",
           tag, fx32_to_float(d.x), fx32_to_float(d.y), fx32_to_float(d.z),
           c.in_contact, fx32_to_float(c.length), fx32_to_float(c.load),
           vrx_fx32_saturated());
}

int main(void)
{
    vrx_vehicle_state v;
    fx_mat3 R;
    fx32 ang85 = (fx32)(int)(85.0 / 360.0 * 65536.0);

    /* Case 1: identity, ride height, at rest. */
    memset(&v, 0, sizeof v);
    v.mass = VRX_SIM_MASS;
    v.position[1] = ref_to_fx(0.45);
    R = fx_mat3_from_euler(v.rotation[0], v.rotation[1], v.rotation[2]);
    show("identity rest", &v, R, 0);

    /* Case 2: 85 deg about axis 2 (rotation[2]). */
    memset(&v, 0, sizeof v);
    v.mass = VRX_SIM_MASS;
    v.position[1] = ref_to_fx(0.45);
    v.rotation[2] = (fx_turn)ang85;
    R = fx_mat3_from_euler(v.rotation[0], v.rotation[1], v.rotation[2]);
    show("rot2=85deg", &v, R, 0);

    /* Case 3: 85 deg about axis 1 (pitch). */
    memset(&v, 0, sizeof v);
    v.mass = VRX_SIM_MASS;
    v.position[1] = ref_to_fx(0.45);
    v.rotation[1] = (fx_turn)ang85;
    R = fx_mat3_from_euler(v.rotation[0], v.rotation[1], v.rotation[2]);
    show("rot1=85deg", &v, R, 0);

    /* Case 4: 90 deg about axis 2. */
    memset(&v, 0, sizeof v);
    v.mass = VRX_SIM_MASS;
    v.position[1] = ref_to_fx(0.45);
    v.rotation[2] = (fx_turn)(int)(0.25 * 65536);
    R = fx_mat3_from_euler(v.rotation[0], v.rotation[1], v.rotation[2]);
    show("rot2=90deg", &v, R, 0);
    return 0;
}
