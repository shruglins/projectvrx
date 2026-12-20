/* Suite 16: determinism check (S4-1). The Saturn disc runs the same script
 * against the same table (platforms/saturn). */

#include "test_harness.h"

#include "core/vrx_determinism.h"
#include "world/track_circuit_v1.h"
#include "world/vrx_track.h"

VRX_TEST(determinism_hashes_match)
{
    vrx_sim_state s;
    vrx_sim_input in;
    uint32_t t, i;

    VRX_CHECK(vrx_track_init(vrx_track_circuit_v1,
                             VRX_TRACK_CIRCUIT_V1_COUNT) > 0, "track init");
    vrx_sim_reset(&s);
    for (t = 1; t <= VRX_DETERMINISM_TICKS; t++) {
        vrx_determinism_input(t - 1, &in);
        vrx_sim_step(&s, &in);
        if (t % VRX_DETERMINISM_INTERVAL == 0) {
            i = t / VRX_DETERMINISM_INTERVAL - 1;
            printf("    tick %u: %08x\n", (unsigned)t,
                   (unsigned)vrx_state_hash(&s));
            VRX_CHECK(vrx_state_hash(&s) == vrx_determinism_expected[i],
                      "same state as the recorded PC and Saturn runs");
        }
    }
}

VRX_TEST(determinism_hash_is_sensitive)
{
    vrx_sim_state a, b;

    vrx_sim_reset(&a);
    b = a;
    VRX_CHECK(vrx_state_hash(&a) == vrx_state_hash(&b), "equal states");
    b.vehicle.position[2] += 1;
    VRX_CHECK(vrx_state_hash(&a) != vrx_state_hash(&b), "one unit of z");
    b = a;
    b.vehicle.wheel_speed[3] += 1;
    VRX_CHECK(vrx_state_hash(&a) != vrx_state_hash(&b), "one unit of wheel");
}

/* The disc runs the same comparison against its hardware divider. */
VRX_TEST(determinism_inline_math_is_exact)
{
#if !VRX_FP_CHECK_OVERFLOW
    VRX_CHECK(vrx_determinism_math_errors(2000000u) == 0,
              "inline fx32 operations equal the reference versions");
    VRX_CHECK(!vrx_fx32_saturated(), "flag left clear");
    (void)fx32_mul(VRX_INT32_MAX_FX, VRX_INT32_MAX_FX);
    VRX_CHECK(vrx_fx32_saturated(), "inline path still reports saturation");
    vrx_fx32_clear_flag();
#endif
}

const vrx_test_case vrx_determinism_tests[] = {
    { "determinism: scripted run matches the table", determinism_hashes_match },
    { "determinism: the hash notices one unit", determinism_hash_is_sensitive },
    { "determinism: inline math is exact", determinism_inline_math_is_exact },
};
const int vrx_determinism_count = (int)(sizeof(vrx_determinism_tests) /
                                        sizeof(vrx_determinism_tests[0]));
