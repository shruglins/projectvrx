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
#include "world/vrx_circuits.h"
#include "world/vrx_scenery.h"
#include "world/track_offroad_8.h"
#include "ai/vrx_race.h"
#include "graphics/vrx_camera.h"
#include "graphics/vrx_palette.h"
#include "graphics/vrx_render.h"
#include "graphics/vrx_scene.h"
#include "physics/vrx_contact.h"

/* Ground tests (suite 19, S5-7 and S5-8): height, slope, banking and
 * bumps under the wheels (D-S5-20, D-S5-21), then the off-road figure 8
 * and the circuit table (D-S5-23, D-S5-24). A stadium like circuit v1 with a hill on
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

/* ---- S5-8: circuits and the off-road figure 8 ---------------------- */

static vrx_track_segment g_v1_segs[256];

/* Loading circuit v1 through the table is exactly vrx_track_init. */
VRX_TEST(circuit_table)
{
    VRX_CHECK(vrx_circuit_get(-1) == NULL &&
                  vrx_circuit_get(VRX_CIRCUIT_COUNT) == NULL,
              "unknown ids");
    VRX_CHECK(vrx_circuit_load(VRX_CIRCUIT_COUNT) == 0, "unknown id loads nothing");
    VRX_CHECK(vrx_track_init(vrx_track_circuit_v1,
                             VRX_TRACK_CIRCUIT_V1_COUNT) == 256, "v1");
    memcpy(g_v1_segs, vrx_track_segments(), sizeof g_v1_segs);
    VRX_CHECK(vrx_circuit_load(VRX_CIRCUIT_OFFROAD_8) == 480, "figure 8");
    VRX_CHECK(vrx_circuit_load(VRX_CIRCUIT_TEST) == 256, "test circuit");
    VRX_CHECK(memcmp(g_v1_segs, vrx_track_segments(), sizeof g_v1_segs) == 0,
              "same segments as vrx_track_init");
    VRX_CHECK(vrx_scenery_get() != NULL, "scenery placed");
}

static fx32 seg_dist_xz(const vrx_track_segment *a, const vrx_track_segment *b)
{
    fx_vec3 d = { fx32_sub(a->center[0], b->center[0]), 0,
                  fx32_sub(a->center[2], b->center[2]) };
    return fx_vec3_len(d);
}

/* The layout the owner asked for: two straights crossing at different
 * heights, banked loops turning opposite ways, bumps only on the flat
 * straight. Measured 2026-12-20: 480 segments, lap 654 m, steepest
 * 15.7 %, 5.4 m between the roads where their barriers overlap. */
VRX_TEST(offroad_layout)
{
    const vrx_track_segment *s;
    int i, j, n, crossings = 0, bad = 0, rough_bad = 0, rough = 0;
    fx32 min_sep = FXM(100), lap = 0, ymax = 0;

    n = vrx_circuit_load(VRX_CIRCUIT_OFFROAD_8);
    s = vrx_track_segments();
    VRX_CHECK(n == 480 && vrx_track_has_relief(), "480 segments, relief");
    for (i = 0; i < n; i++) {
        lap = fx32_add(lap, seg_dist_xz(&s[i], &s[(i + 1) % n]));
        ymax = s[i].center[1] > ymax ? s[i].center[1] : ymax;
        if (s[i].roughness > 0) {
            rough++;
            /* Bumps only on the lower straight: level, unbanked, gravel. */
            if (s[i].center[1] > FXM(0.05) || s[i].center[1] < -FXM(0.05) ||
                s[i].banking != 0 || s[i].surface_type != VRX_SURFACE_GRAVEL) {
                rough_bad++;
            }
        }
        for (j = i + 40; j < n; j++) {
            fx32 need, dy;

            if (n - (j - i) < 40) {
                continue;
            }
            need = fx32_add(fx32_add(s[i].width >> 1, s[i].barrier),
                            fx32_add(s[j].width >> 1, s[j].barrier));
            if (seg_dist_xz(&s[i], &s[j]) >= need) {
                continue;
            }
            dy = fx32_sub(s[i].center[1], s[j].center[1]);
            dy = dy < 0 ? -dy : dy;
            crossings++;
            min_sep = dy < min_sep ? dy : min_sep;
            if (dy < FXM(5)) {
                bad++;
            }
        }
    }
    VRX_CHECK(lap > FXM(640) && lap < FXM(670), "lap about 654 m");
    VRX_CHECK(crossings > 0 && bad == 0,
              "the roads only meet at the crossing, 5 m or more apart");
    VRX_CHECK(min_sep > FXM(5), "bridge at least 5 m above the tunnel road");
    VRX_CHECK(ymax > FXM(5.4) && ymax < FXM(5.6), "bridge 5.5 m high");
    VRX_CHECK(rough > 50 && rough_bad == 0, "bumps only on the flat straight");
    /* Loop A (around segment 140) turns left and banks right edge up;
     * loop B (around 380) the other way. */
    {
        int ha = (int16_t)(fx_atan2(s[144].tangent[0], s[144].tangent[2]) -
                           fx_atan2(s[140].tangent[0], s[140].tangent[2]));
        int hb = (int16_t)(fx_atan2(s[384].tangent[0], s[384].tangent[2]) -
                           fx_atan2(s[380].tangent[0], s[380].tangent[2]));
        VRX_CHECK(ha < 0 && (int16_t)s[140].banking < 0,
                  "loop A: left turn, banked for it");
        VRX_CHECK(hb > 0 && (int16_t)s[380].banking > 0,
                  "loop B: right turn, banked for it");
    }
}

/* At the crossing a search without a hint picks the road the point is on;
 * with the car's own hint the ground is its own road. */
VRX_TEST(offroad_crossing_levels)
{
    fx32 low[3] = { 0, FXM(0.45), 0 }, high[3] = { 0, FXM(5.95), 0 };
    vrx_track_hit hl, hh;
    vrx_track_ground gl, gh;
    const vrx_track_segment *s;

    vrx_circuit_load(VRX_CIRCUIT_OFFROAD_8);
    s = vrx_track_segments();
    VRX_CHECK(vrx_track_detect(low, -1, &hl) && vrx_track_detect(high, -1, &hh),
              "found");
    VRX_CHECK(s[hl.segment].center[1] < FXM(0.1) &&
                  s[hh.segment].center[1] > FXM(5),
              "each point finds its own road");
    VRX_CHECK(vrx_track_ground_at(low, hl.segment, &gl) &&
                  vrx_track_ground_at(high, hh.segment, &gh),
              "ground found");
    VRX_CHECK(gl.height > -FXM(0.05) && gl.height < FXM(0.05) &&
                  gh.height > FXM(5.4),
              "tunnel floor and bridge deck");
    {
        /* Cars at the same XZ on the two levels do not touch. */
        vrx_opponent a, b;

        vrx_opponent_reset(&a);
        vrx_opponent_reset(&b);
        b.body.position[1] = FXM(6);
        VRX_CHECK(vrx_contact_solve(&a.body, &b.body) == 0,
                  "no contact through the bridge");
        b.body.position[1] = a.body.position[1];
        VRX_CHECK(vrx_contact_solve(&a.body, &b.body) == 1,
                  "contact at the same level");
    }
}

/* Barrier posts: walls in the tunnel, rails kept on the bridge above it. */
VRX_TEST(offroad_scenery)
{
    const vrx_scenery *scn;
    int i, side, walls = 0, rails_high = 0;

    vrx_circuit_load(VRX_CIRCUIT_OFFROAD_8);
    scn = vrx_scenery_get();
    VRX_CHECK(scn != NULL, "placed");
    for (side = 0; side < 2; side++) {
        for (i = 0; i < scn->post_count; i++) {
            walls += scn->post_top[side][i] != 0 && scn->post_ok[side][i];
            rails_high += scn->post[side][i].y > FXM(5) &&
                          scn->post_ok[side][i];
        }
    }
    VRX_CHECK(walls >= 6, "tunnel walls under the bridge");
    VRX_CHECK(rails_high >= 6, "rails on the bridge");
    /* No start gantry here: its right leg would stand under the bridge
     * ramp, 9 m from its edge (the placement rule drops it). */
    VRX_CHECK(!scn->has_gantry, "no start gantry under the ramp");
}

/* From inside the tunnel the picture shows the road and the sky past the
 * bridge, not one colour over everything (the deck used to wrap). */
static uint8_t g_fb[VRX_RENDER_WIDTH * VRX_RENDER_HEIGHT * 3];

static int64_t no_clock(void)
{
    return 0;
}

VRX_TEST(offroad_tunnel_picture)
{
    vrx_sim_state sim;
    vrx_render_scene scene;
    vrx_chase_camera cam;
    const vrx_track_segment *s;
    int i, sky = 0, road = 0, seg = 8;
    const uint8_t *sky_c = vrx_palette[VRX_COLOR_SKY];
    const uint8_t *road_c = vrx_palette[VRX_COLOR_ROAD + VRX_SURFACE_GRAVEL];

    vrx_circuit_load(VRX_CIRCUIT_OFFROAD_8);
    s = vrx_track_segments();
    vrx_sim_reset(&sim);
    sim.vehicle.position[0] = s[seg].center[0];
    sim.vehicle.position[2] = s[seg].center[2];
    sim.vehicle.rotation[0] = fx_atan2(s[seg].tangent[0], s[seg].tangent[2]);
    sim.track_hint = (int16_t)seg;
    memset(&scene, 0, sizeof scene);
    vrx_scene_set_car(&scene, &sim);
    scene.draw_ground = scene.draw_track = scene.draw_scenery = 1;
    vrx_chase_camera_reset(&cam);
    vrx_chase_camera_update(&cam, &sim, &scene);
    vrx_render_init(no_clock);
    vrx_render_set_opponents(NULL, 0);
    vrx_render_frame(&scene, g_fb, NULL);
    for (i = 0; i < VRX_RENDER_WIDTH * VRX_RENDER_HEIGHT; i++) {
        const uint8_t *p = &g_fb[i * 3];
        sky += p[0] == sky_c[0] && p[1] == sky_c[1] && p[2] == sky_c[2];
        road += p[0] == road_c[0] && p[1] == road_c[1] && p[2] == road_c[2];
    }
    VRX_CHECK(sky > 5000 && road > 20000, "road and sky visible in the tunnel");
}

/* One lap from the grid on the figure 8 with the slow test driver: the
 * player goes over the bridge and through the tunnel, all six finish,
 * nothing saturates, and the result is pinned. */
static vrx_race g_race8;
/* The pin (2026-12-20) is in core/vrx_determinism.c: the Saturn disc
 * compares with it too. */

VRX_TEST(offroad_one_lap)
{
    int t = 0, places = 0, i;
    fx32 bridge = 0, tunnel = FXM(9);

    vrx_circuit_load(VRX_CIRCUIT_OFFROAD_8);
    vrx_fx32_clear_flag();
    vrx_race_start(&g_race8, 6, 5, 1);
    while (g_race8.phase != VRX_RACE_FINISHED && t++ < 60 * 120) {
        vrx_sim_input in;
        const fx32 *p = g_race8.player.vehicle.position;

        vrx_determinism_drive(&g_race8.player, &in);
        vrx_race_step(&g_race8, &in);
        if (p[0] > -FXM(2) && p[0] < FXM(2) && p[2] > -FXM(2) &&
            p[2] < FXM(2)) {
            bridge = p[1] > bridge ? p[1] : bridge;
            tunnel = p[1] < tunnel ? p[1] : tunnel;
        }
    }
    for (i = 0; i < 6; i++) {
        places |= 1 << g_race8.finish_place[i];
    }
    printf("    figure 8: finished at tick %u, hash %08x\n",
           (unsigned)vrx_race_tick(&g_race8),
           (unsigned)vrx_race_hash(&g_race8));
    VRX_CHECK(g_race8.phase == VRX_RACE_FINISHED && places == 0x7E,
              "six finishers");
    VRX_CHECK(bridge > FXM(5.8) && tunnel < FXM(0.6),
              "over the bridge (CoM 5.9 m) and through the tunnel (0.45 m)");
    VRX_CHECK(!vrx_fx32_saturated(), "no saturation");
    VRX_CHECK(vrx_race_tick(&g_race8) ==
                      vrx_determinism_offroad_lap[1].ticks &&
                  vrx_race_hash(&g_race8) ==
                      vrx_determinism_offroad_lap[1].hash,
              "result as pinned");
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
    { "circuits: table", circuit_table },
    { "figure 8: layout", offroad_layout },
    { "figure 8: crossing levels", offroad_crossing_levels },
    { "figure 8: scenery", offroad_scenery },
    { "figure 8: tunnel picture", offroad_tunnel_picture },
    { "figure 8: one lap", offroad_one_lap },
};
const int vrx_ground_count =
    (int)(sizeof vrx_ground_tests / sizeof vrx_ground_tests[0]);
