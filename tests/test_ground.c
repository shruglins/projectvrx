#include "test_harness.h"

#include <string.h>

#include "core/vrx_determinism.h"
#include "core/vrx_sim.h"
#include "math/fx_trig.h"
#include "math/fx_vec3.h"
#include "physics/vrx_physics.h"
#include "world/track_circuit_v1.h"
#include "world/vrx_track.h"
#include "world/vrx_track_mesh.h"

/* Ground tests (suite 19, S5-7): height, slope, banking and bumps under
 * the wheels (D-S5-20, D-S5-21). A stadium like circuit v1 with a hill on
 * the right straight, banked curves and a bumpy left straight. */

#define FXM(m) ((fx32)((m) * 65536))
#define BANK (-1000) /* both curves turn left: the right (+X side) edge up */

static const vrx_track_cp g_hill[16] = {
    { { FXM(0),      FXM(2.5), FXM(0)    }, FXM(12), 0, VRX_SURFACE_DRY_ASPHALT },
    { { FXM(0),      FXM(0), FXM(30)   }, FXM(12), 0, VRX_SURFACE_DRY_ASPHALT },
    { { FXM(0),      FXM(0), FXM(60)   }, FXM(12), 0, VRX_SURFACE_DRY_ASPHALT },
    { { FXM(-11.72), FXM(0.6), FXM(88.28) }, FXM(12), BANK, VRX_SURFACE_DRY_ASPHALT },
    { { FXM(-40),    FXM(0.6), FXM(100)   }, FXM(12), BANK, VRX_SURFACE_DRY_ASPHALT },
    { { FXM(-68.28), FXM(0.6), FXM(88.28) }, FXM(12), BANK, VRX_SURFACE_DRY_ASPHALT },
    { { FXM(-80),    FXM(0), FXM(60)   }, FXM(12), 0, VRX_SURFACE_GRAVEL },
    { { FXM(-80),    FXM(0), FXM(30)   }, FXM(12), 0, VRX_SURFACE_GRAVEL },
    { { FXM(-80),    FXM(0), FXM(0)    }, FXM(12), 0, VRX_SURFACE_GRAVEL },
    { { FXM(-80),    FXM(0), FXM(-30)  }, FXM(12), 0, VRX_SURFACE_GRAVEL },
    { { FXM(-80),    FXM(0), FXM(-60)  }, FXM(12), 0, VRX_SURFACE_GRAVEL },
    { { FXM(-68.28), FXM(0.6), FXM(-88.28) }, FXM(12), BANK, VRX_SURFACE_DRY_ASPHALT },
    { { FXM(-40),    FXM(0.6), FXM(-100)  }, FXM(12), BANK, VRX_SURFACE_DRY_ASPHALT },
    { { FXM(-11.72), FXM(0.6), FXM(-88.28) }, FXM(12), BANK, VRX_SURFACE_DRY_ASPHALT },
    { { FXM(0),      FXM(0), FXM(-60)  }, FXM(12), 0, VRX_SURFACE_DRY_ASPHALT },
    { { FXM(0),      FXM(0), FXM(-30)  }, FXM(12), 0, VRX_SURFACE_DRY_ASPHALT },
};

#define ROUGH FXM(0.04)
static const vrx_track_cp_ext g_hill_ext[16] = {
    { 0, 0 }, { 0, 0 }, { 0, 0 }, { 0, 0 }, { 0, 0 }, { 0, 0 },
    { 0, 0 }, { ROUGH, 0 }, { ROUGH, 0 }, { ROUGH, 0 }, { 0, 0 },
    { 0, 0 }, { 0, 0 }, { 0, 0 }, { 0, 0 }, { 0, FXM(2) },
};

static void hill_setup(void)
{
    vrx_track_init_ext(g_hill, g_hill_ext, 16);
}

static fx32 ground_h(fx32 x, fx32 z, int hint, fx32 slope[2])
{
    fx32 p[3];
    vrx_track_ground g;

    p[0] = x;
    p[1] = FXM(0.3);
    p[2] = z;
    vrx_track_ground_at(p, hint, &g);
    if (slope != NULL) {
        slope[0] = g.slope[0];
        slope[1] = g.slope[1];
    }
    return g.height;
}

static int seg_near(fx32 x, fx32 z)
{
    fx32 p[3] = { 0, 0, 0 };
    vrx_track_hit hit;

    p[0] = x;
    p[2] = z;
    vrx_track_detect(p, -1, &hit);
    return hit.segment;
}

static fx32 absf(fx32 v)
{
    return v < 0 ? -v : v;
}

/* Circuit v1 is flat: no relief, ground 0, and no search at all. */
VRX_TEST(ground_flat_circuit)
{
    fx32 p[3] = { FXM(3), FXM(0.4), FXM(17) };
    vrx_track_ground g;

    vrx_track_init(vrx_track_circuit_v1, VRX_TRACK_CIRCUIT_V1_COUNT);
    VRX_CHECK(!vrx_track_has_relief(), "circuit v1 has no relief");
    VRX_CHECK(vrx_track_ground_at(p, 5, &g) == 1, "answers");
    VRX_CHECK(g.height == 0 && g.slope[0] == 0 && g.slope[1] == 0,
              "flat ground at y = 0");
    VRX_CHECK(vrx_track_segments()[3].barrier == VRX_TRACK_BARRIER_MARGIN &&
                  vrx_track_segments()[3].roughness == 0,
              "default barrier 9 m, smooth");
    hill_setup();
    VRX_CHECK(vrx_track_has_relief(), "the hill circuit has relief");
}

/* The extras are checked like the rest of a control point. */
VRX_TEST(ground_ext_rejections)
{
    vrx_track_cp_ext bad[16];

    memcpy(bad, g_hill_ext, sizeof bad);
    bad[4].roughness = -1;
    VRX_CHECK(vrx_track_init_ext(g_hill, bad, 16) == 0, "negative roughness");
    memcpy(bad, g_hill_ext, sizeof bad);
    bad[4].barrier = -1;
    VRX_CHECK(vrx_track_init_ext(g_hill, bad, 16) == 0, "negative barrier");
    VRX_CHECK(vrx_track_init_ext(g_hill, NULL, 16) == 256, "no extras");
    VRX_CHECK(vrx_track_segments()[100].barrier == VRX_TRACK_BARRIER_MARGIN,
              "no extras: 9 m barrier");
    hill_setup();
    VRX_CHECK(vrx_track_segments()[15 * 16].barrier == FXM(2),
              "cp 15 barrier 2 m");
    VRX_CHECK(vrx_track_segments()[14 * 16 + 8].barrier < FXM(9) &&
                  vrx_track_segments()[14 * 16 + 8].barrier > FXM(2),
              "barrier interpolates across the span");
}

/* On the hill: the height follows the centres and the slope is the
 * height's own gradient (finite difference over +-0.25 m). */
VRX_TEST(ground_hill_slope)
{
    int bad = 0, k;

    hill_setup();
    VRX_CHECK(absf(ground_h(0, 0, 0, NULL) - FXM(2.5)) < FXM(0.01),
              "top of the hill at cp 0");
    for (k = -50; k <= 50; k += 5) {
        fx32 z = FXM(k), x = FXM(2), s[2];
        int seg = seg_near(x, z);
        fx32 h = ground_h(x, z, seg, s);
        fx32 dz = fx32_sub(ground_h(x, z + FXM(0.25), seg, NULL),
                           ground_h(x, z - FXM(0.25), seg, NULL)) * 2;
        fx32 dx = fx32_sub(ground_h(x + FXM(0.25), z, seg, NULL),
                           ground_h(x - FXM(0.25), z, seg, NULL)) * 2;
        if (absf(fx32_sub(dz, s[1])) > FXM(0.02) ||
            absf(fx32_sub(dx, s[0])) > FXM(0.02) || h < -FXM(0.3) ||
            h > FXM(2.6)) { /* the spline dips 0.2 m below 0 either side */
            bad++;
        }
    }
    VRX_CHECK(bad == 0, "slope = gradient of the height on the hill");
    {
        fx32 s[2];

        ground_h(FXM(1), FXM(-15), seg_near(FXM(1), FXM(-15)), s);
        VRX_CHECK(s[1] > FXM(0.05), "uphill toward the top");
        ground_h(FXM(1), FXM(15), seg_near(FXM(1), FXM(15)), s);
        VRX_CHECK(s[1] < -FXM(0.05), "downhill after it");
    }
}

/* Banking: the ground under the road edges is where the mesh puts them,
 * and the + (right, +X side) edge is the high one for this negative bank. */
VRX_TEST(ground_bank_matches_mesh)
{
    static fx32 verts[256 * 6];
    const vrx_track_segment *segs;
    int i, bad = 0, checked = 0;

    hill_setup();
    segs = vrx_track_segments();
    VRX_CHECK(vrx_track_mesh_build(segs, 256, verts) == 512, "mesh builds");
    for (i = 3 * 16; i < 6 * 16; i++) {
        int e;
        for (e = 0; e < 2; e++) {
            /* 5 cm inside the edge, toward the centre. */
            fx32 x = fx32_add(verts[i * 6 + e * 3],
                              fx32_mul(fx32_sub(segs[i].center[0],
                                                verts[i * 6 + e * 3]), 840));
            fx32 z = fx32_add(verts[i * 6 + e * 3 + 2],
                              fx32_mul(fx32_sub(segs[i].center[2],
                                                verts[i * 6 + e * 3 + 2]), 840));
            fx32 h = ground_h(x, z, i, NULL);
            /* Within 6 cm: the mesh blends between segments, the ground
             * uses the nearest one (bank changes at span ends). */
            if (absf(fx32_sub(h, verts[i * 6 + e * 3 + 1])) > FXM(0.06)) {
                bad++;
            }
            checked++;
        }
        if (verts[i * 6 + 1] <= verts[i * 6 + 4]) {
            bad++; /* vertex 0 = +X side must be the high one */
        }
    }
    VRX_CHECK(checked == 96 && bad == 0,
              "ground at the edges = mesh edges, +X edge high");
    {
        /* Beyond the edge: flat at the edge height out to the barrier. */
        int seg = 4 * 16;
        fx32 r[2], cx = segs[seg].center[0], cz = segs[seg].center[2], s[2];
        fx32 h1, h2;

        {
            fx_vec3 t = { segs[seg].tangent[0], 0, segs[seg].tangent[2] };
            fx_vec3 y = { 0, VRX_ONE, 0 };
            fx_vec3 rr = fx_vec3_cross(t, y);
            fx_vec3_normalize(&rr);
            r[0] = rr.x;
            r[1] = rr.z;
        }
        h1 = ground_h(fx32_add(cx, fx32_mul(r[0], FXM(7))),
                      fx32_add(cz, fx32_mul(r[1], FXM(7))), seg, NULL);
        h2 = ground_h(fx32_add(cx, fx32_mul(r[0], FXM(12))),
                      fx32_add(cz, fx32_mul(r[1], FXM(12))), seg, s);
        VRX_CHECK(absf(fx32_sub(h1, h2)) < FXM(0.01) &&
                      absf(s[0]) < FXM(0.01) && absf(s[1]) < FXM(0.01),
                  "off the road: flat at the edge height");
        VRX_CHECK(h1 > segs[seg].center[1], "right edge above the centre");
    }
}

/* Bumps only where the roughness is, within +-roughness, and the slope is
 * their gradient. */
VRX_TEST(ground_bumps)
{
    fx32 lo = 0, hi = 0;
    int k, bad = 0;

    hill_setup();
    for (k = 0; k < 400; k++) {
        fx32 z = FXM(25) - k * FXM(0.125);
        fx32 x = FXM(-80) + ((k * 7) % 11 - 5) * FXM(0.5);
        int seg = seg_near(x, z);
        fx32 s[2];
        fx32 h = ground_h(x, z, seg, s);
        fx32 dz = fx32_sub(ground_h(x, z + FXM(0.02), seg, NULL),
                           ground_h(x, z - FXM(0.02), seg, NULL)) * 25;
        fx32 dx = fx32_sub(ground_h(x + FXM(0.02), z, seg, NULL),
                           ground_h(x - FXM(0.02), z, seg, NULL)) * 25;

        lo = k == 0 || h < lo ? h : lo;
        hi = k == 0 || h > hi ? h : hi;
        if (absf(fx32_sub(dz, s[1])) > FXM(0.01) ||
            absf(fx32_sub(dx, s[0])) > FXM(0.01)) {
            bad++;
        }
    }
    VRX_CHECK(hi <= ROUGH + FXM(0.002) && lo >= -ROUGH - FXM(0.002),
              "bumps within +-roughness");
    VRX_CHECK(fx32_sub(hi, lo) > ROUGH, "bumps really there");
    VRX_CHECK(bad == 0, "bump slope = gradient of the height");
    {
        /* The right straight away from the hill has none. */
        fx32 h1 = ground_h(FXM(1), FXM(-45), seg_near(FXM(1), FXM(-45)), NULL);
        fx32 h2 = ground_h(FXM(1.5), FXM(-45.7),
                           seg_near(FXM(1.5), FXM(-45.7)), NULL);
        VRX_CHECK(absf(fx32_sub(h1, h2)) < FXM(0.01), "smooth elsewhere");
    }
}

/* A parked car on the hill rolls down; with the brake it stays. */
VRX_TEST(ground_car_on_the_hill)
{
    vrx_sim_state s;
    vrx_sim_input in = { 0, 0, 0 };
    int i;

    hill_setup();
    vrx_sim_reset(&s);
    s.vehicle.position[2] = FXM(-14);
    s.vehicle.position[1] = fx32_add(s.vehicle.position[1],
                                     ground_h(0, FXM(-14), -1, NULL));
    s.track_hint = (int16_t)seg_near(0, FXM(-14));
    for (i = 0; i < 180; i++) {
        vrx_sim_step(&s, &in);
    }
    VRX_CHECK(s.vehicle.position[2] < FXM(-14.5) &&
                  s.vehicle.velocity[2] < -FXM(0.3),
              "rolls back down the hill (no reverse gear, so backwards)");

    vrx_sim_reset(&s);
    s.vehicle.position[2] = FXM(-14);
    s.vehicle.position[1] = fx32_add(s.vehicle.position[1],
                                     ground_h(0, FXM(-14), -1, NULL));
    s.track_hint = (int16_t)seg_near(0, FXM(-14));
    in.brake = VRX_ONE;
    for (i = 0; i < 180; i++) {
        vrx_sim_step(&s, &in);
    }
    VRX_CHECK(absf(fx32_sub(s.vehicle.position[2], FXM(-14))) < FXM(0.1),
              "held by the brake");
    VRX_CHECK((int16_t)s.vehicle.rotation[1] > 200,
              "nose up on the uphill (pitch > 1 deg)");
    VRX_CHECK(!vrx_fx32_saturated(), "no saturation");
}

/* On the banked curve the car leans with the road: the right (+X) edge is
 * high, so the right side is up (negative roll). */
VRX_TEST(ground_car_leans_with_the_bank)
{
    vrx_sim_state s;
    vrx_sim_input in = { 0, VRX_ONE, 0 };
    const vrx_track_segment *sg;
    int i, seg = 4 * 16;

    hill_setup();
    sg = &vrx_track_segments()[seg];
    vrx_sim_reset(&s);
    s.vehicle.position[0] = sg->center[0];
    s.vehicle.position[2] = sg->center[2];
    s.vehicle.position[1] = fx32_add(s.vehicle.position[1], sg->center[1]);
    s.vehicle.rotation[0] = fx_atan2(sg->tangent[0], sg->tangent[2]);
    s.track_hint = (int16_t)seg;
    for (i = 0; i < 240; i++) {
        vrx_sim_step(&s, &in);
    }
    {
        int roll = (int16_t)s.vehicle.rotation[2];
        VRX_CHECK(roll < -(1000 * 3 / 4) && roll > -(1000 * 5 / 4),
                  "rolled with the bank (within 25 %)");
    }
}

/* Over the bumps the wheel loads swing much more than on smooth road, the
 * run repeats bit for bit and nothing saturates. */
static uint32_t bumpy_run(fx32 x, fx32 *load_lo, fx32 *load_hi)
{
    vrx_sim_state s;
    vrx_sim_input in = { VRX_ONE, 0, 0 };
    vrx_sim_telemetry t;
    int i;

    vrx_sim_reset(&s);
    s.vehicle.position[0] = x;
    s.vehicle.position[2] = FXM(55);
    s.vehicle.rotation[0] = 32768; /* down the left straight, -Z */
    s.track_hint = (int16_t)seg_near(x, FXM(55));
    *load_lo = FXM(30000);
    *load_hi = 0;
    for (i = 0; i < 240; i++) {
        vrx_sim_step_telemetry(&s, &in, &t);
        if (i >= 90) {
            int w;
            for (w = 0; w < 4; w++) {
                if (t.wheel[w].load < *load_lo) *load_lo = t.wheel[w].load;
                if (t.wheel[w].load > *load_hi) *load_hi = t.wheel[w].load;
            }
        }
    }
    return vrx_state_hash(&s);
}

VRX_TEST(ground_bumps_shake_the_car)
{
    fx32 lo, hi, lo2, hi2;
    uint32_t h1, h2;

    hill_setup();
    vrx_fx32_clear_flag();
    h1 = bumpy_run(FXM(-80), &lo, &hi);
    h2 = bumpy_run(FXM(-80), &lo2, &hi2);
    VRX_CHECK(h1 == h2 && lo == lo2 && hi == hi2, "repeats bit for bit");
    VRX_CHECK(fx32_sub(hi, lo) > FXM(2500), "loads swing over the bumps");
    VRX_CHECK(!vrx_fx32_saturated(), "no saturation over the bumps");
}

const vrx_test_case vrx_ground_tests[] = {
    { "ground: flat circuit", ground_flat_circuit },
    { "ground: extras checked", ground_ext_rejections },
    { "ground: hill height and slope", ground_hill_slope },
    { "ground: banking matches the mesh", ground_bank_matches_mesh },
    { "ground: bumps", ground_bumps },
    { "ground: car on the hill", ground_car_on_the_hill },
    { "ground: car leans with the bank", ground_car_leans_with_the_bank },
    { "ground: bumps shake the car", ground_bumps_shake_the_car },
};
const int vrx_ground_count =
    (int)(sizeof vrx_ground_tests / sizeof vrx_ground_tests[0]);
