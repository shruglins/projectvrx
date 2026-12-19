#include "test_harness.h"

#include <math.h>
#include <string.h>

#include "core/vrx_sim.h"
#include "physics/vrx_barrier.h"
#include "world/track_circuit_v1.h"
#include "world/vrx_track.h"
#include "world/vrx_track_mesh.h"

/* Track geometry and collision suite (S3b-6, D-S3-36; spec section 16).
 * Generation, mesh and surface basics live in test_track.c; this suite
 * owns whole-circuit geometry, the barrier query and the car's response.
 * Geometry is checked against a brute-force double reference. The two may
 * differ by up to 0.08 m: the engine measures along each segment's start
 * tangent (D-S3-19), the reference along the chord, and the circuit turns
 * at most 4.49 deg per 2.05 m segment (2.05 * sin(4.49/2)). Measured max
 * 0.071 m, 2026-12-19; hence the 0.10 m bands. */

#define FXM(m) ((fx32)((m) * 65536))

static int circuit_init(void)
{
    uint16_t n = vrx_track_init(vrx_track_circuit_v1,
                                VRX_TRACK_CIRCUIT_V1_COUNT);
    VRX_CHECK(n == 256, "Prototype 01 circuit generates");
    return (int)n;
}

static double d(fx32 x)
{
    return (double)x / 65536.0;
}

/* Reference: XZ distance from (px, pz) to the closed centreline polyline. */
static double ref_distance(double px, double pz)
{
    const vrx_track_segment *s = vrx_track_segments();
    int n = vrx_track_get()->header.segment_count;
    double best = 1e30;
    int i;

    for (i = 0; i < n; i++) {
        const vrx_track_segment *a = &s[i], *b = &s[(i + 1) % n];
        double ax = d(a->center[0]), az = d(a->center[2]);
        double bx = d(b->center[0]) - ax, bz = d(b->center[2]) - az;
        double t = ((px - ax) * bx + (pz - az) * bz) / (bx * bx + bz * bz);
        double dist;
        t = t < 0.0 ? 0.0 : t > 1.0 ? 1.0 : t;
        dist = hypot(px - ax - t * bx, pz - az - t * bz);
        if (dist < best) {
            best = dist;
        }
    }
    return best;
}

/* Deepest outline point beyond the barrier, by the double reference.
 * Circuit v1 has constant width, so the line is width/2 + margin. */
static double ref_penetration(const vrx_vehicle_state *v)
{
    double limit = d(vrx_track_segments()[0].width) / 2.0 +
                   d(VRX_TRACK_BARRIER_MARGIN);
    double worst = -1e30;
    int i;

    for (i = 0; i < VRX_BARRIER_POINT_COUNT; i++) {
        fx32 p[3];
        double pen;
        vrx_barrier_point(v, i, p);
        pen = ref_distance(d(p[0]), d(p[2])) - limit;
        if (pen > worst) {
            worst = pen;
        }
    }
    return worst;
}

static double planar_energy(const vrx_vehicle_state *v)
{
    double vx = d(v->velocity[0]), vz = d(v->velocity[2]);
    double w = d(v->angular_velocity[1]);
    return 0.5 * d(v->mass) * (vx * vx + vz * vz) +
           0.5 * d(v->yaw_inertia) * w * w;
}

static double speed(const vrx_vehicle_state *v)
{
    return hypot(d(v->velocity[0]), d(v->velocity[2]));
}

/* Car on the start straight at lateral x, heading `yaw`, moving along its
 * nose at v m/s. */
static void place(vrx_sim_state *s, fx32 x, fx_turn yaw, double v)
{
    double a = (double)yaw * 6.283185307179586 / 65536.0;
    int w;
    vrx_sim_reset(s);
    s->vehicle.position[0] = x;
    s->vehicle.rotation[0] = yaw;
    s->vehicle.velocity[0] = (fx32)(v * sin(a) * 65536.0);
    s->vehicle.velocity[2] = (fx32)(v * cos(a) * 65536.0);
    for (w = 0; w < 4; w++) {
        s->vehicle.wheel_speed[w] = (fx32)(v * 65536.0);
    }
}

/* Every segment: edges at +-width/2, square to the tangent; consecutive
 * centres evenly spaced; tangents pointing along the loop. */
VRX_TEST(test_geometry_whole_circuit)
{
    static fx32 mesh[256 * 2 * 3];
    const vrx_track_segment *s;
    int n = circuit_init(), i, bad_width = 0, bad_square = 0;
    int bad_spacing = 0, bad_tangent = 0;

    if (n != 256) {
        return;
    }
    s = vrx_track_segments();
    VRX_CHECK(vrx_track_mesh_build(s, (uint16_t)n, mesh) == 512, "mesh builds");
    for (i = 0; i < n; i++) {
        const fx32 *l = &mesh[i * 6], *r = &mesh[i * 6 + 3];
        const vrx_track_segment *nx = &s[(i + 1) % n];
        double ex = d(r[0]) - d(l[0]), ez = d(r[2]) - d(l[2]);
        double tx = d(s[i].tangent[0]), tz = d(s[i].tangent[2]);
        double cx = d(nx->center[0]) - d(s[i].center[0]);
        double cz = d(nx->center[2]) - d(s[i].center[2]);
        double gap = hypot(cx, cz);

        bad_width += fabs(hypot(ex, ez) - d(s[i].width)) > 0.01;
        bad_square += fabs(ex * tx + ez * tz) > 0.01;
        bad_spacing += gap < 1.5 || gap > 2.5;
        bad_tangent += (cx * tx + cz * tz) < 0.99 * gap;
    }
    VRX_CHECK(bad_width == 0, "edge separation equals the road width");
    VRX_CHECK(bad_square == 0, "edges are square to the tangent");
    VRX_CHECK(bad_spacing == 0, "centres evenly spaced, closing pair included");
    VRX_CHECK(bad_tangent == 0, "tangents follow the loop, closing pair included");
}

/* Physics and visuals agree: just inside every mesh edge is road, just
 * outside is grass. */
VRX_TEST(test_geometry_surface_matches_mesh)
{
    static fx32 mesh[256 * 2 * 3];
    int n = circuit_init(), i, e, bad_in = 0, bad_out = 0;

    if (n != 256) {
        return;
    }
    vrx_track_mesh_build(vrx_track_segments(), (uint16_t)n, mesh);
    for (i = 0; i < n * 2; i++) {
        const fx32 *v = &mesh[i * 3];
        const fx32 *c = vrx_track_segments()[i / 2].center;
        for (e = 0; e < 2; e++) {
            /* 0.1 m either side of a 6 m half width */
            double f = e ? 6.1 / 6.0 : 5.9 / 6.0;
            fx32 p[3];
            vrx_track_hit hit;
            p[0] = (fx32)(c[0] + (v[0] - c[0]) * f);
            p[1] = 0;
            p[2] = (fx32)(c[2] + (v[2] - c[2]) * f);
            if (!vrx_track_detect(p, -1, &hit)) {
                bad_in++;
            } else if (e) {
                bad_out += hit.surface_type != VRX_SURFACE_GRASS;
            } else {
                bad_in += hit.surface_type != VRX_SURFACE_DRY_ASPHALT;
            }
        }
    }
    VRX_CHECK(bad_in == 0, "0.1 m inside the drawn edge is road");
    VRX_CHECK(bad_out == 0, "0.1 m outside the drawn edge is grass");
}

/* Barrier query vs the double reference over the whole area, infield and
 * far outside included. */
VRX_TEST(test_barrier_matches_reference)
{
    int x, z, bad_dist = 0, bad_normal = 0, bad_call = 0;
    double worst = 0.0;

    if (circuit_init() != 256) {
        return;
    }
    for (x = -400; x <= 320; x += 7) {
        for (z = -420; z <= 420; z += 9) {
            fx32 p[3] = { FXM(x), 0, FXM(z) };
            vrx_track_barrier_hit hit;
            double ref = ref_distance(x, z), err, nx, nz;
            if (!vrx_track_barrier(p, -1, &hit)) {
                bad_call++;
                continue;
            }
            err = fabs(d(hit.distance) - ref);
            worst = err > worst ? err : worst;
            bad_dist += fabs(d(hit.penetration) - (ref - 15.0)) > 0.10;
            nx = d(hit.normal[0]);
            nz = d(hit.normal[1]);
            /* Unit length, and stepping along it moves away from the road. */
            if (ref > 0.5 && (fabs(hypot(nx, nz) - 1.0) > 0.001 ||
                ref_distance(x + 0.1 * nx, z + 0.1 * nz) <= ref)) {
                /* The infield has a ridge midway between the two sides
                 * where a step can cross to the other half. */
                bad_normal += ref < 35.0 || x < -80 || x > 0;
            }
        }
    }
    printf("       barrier distance error vs reference: max %.4f m\n", worst);
    VRX_CHECK(bad_call == 0, "query succeeds everywhere");
    VRX_CHECK(bad_dist == 0, "penetration within 10 cm of the reference");
    VRX_CHECK(bad_normal == 0, "normal is unit length and points outward");
}

VRX_TEST(test_barrier_query_rejects)
{
    fx32 p[3] = { 0, 0, 0 };
    vrx_track_barrier_hit hit;
    if (circuit_init() != 256) {
        return;
    }
    VRX_CHECK(!vrx_track_barrier(NULL, 0, &hit), "NULL position rejected");
    VRX_CHECK(!vrx_track_barrier(p, 0, NULL), "NULL output rejected");
    VRX_CHECK(!vrx_track_barrier(p, 256, &hit), "hint past the end rejected");
    VRX_CHECK(vrx_track_barrier(p, 0, &hit) && hit.distance == 0 &&
              hit.normal[0] == 0 && hit.normal[1] == 0,
              "centreline: zero distance, zero normal");
}

/* Away from the barrier the solve must not change a single bit. */
VRX_TEST(test_barrier_inside_is_untouched)
{
    vrx_sim_state s;
    int yaw, changed = 0;

    if (circuit_init() != 256) {
        return;
    }
    for (yaw = 0; yaw < 65536; yaw += 2048) {
        vrx_vehicle_state before;
        place(&s, FXM(12), (fx_turn)yaw, 20.0); /* nose reaches 14.6 < 15 m */
        before = s.vehicle;
        changed += vrx_barrier_solve(&s.vehicle, 0) != 0;
        changed += memcmp(&before, &s.vehicle, sizeof before) != 0;
    }
    VRX_CHECK(changed == 0, "no contact -> state bit-identical");
}

/* One impact at every approach angle and up to 40 m/s: no energy gain, no
 * point left beyond the line, not still moving into the wall. */
VRX_TEST(test_barrier_impact_sweep)
{
    vrx_sim_state s;
    int yaw, v, gained = 0, through = 0, inward = 0, hits = 0;

    if (circuit_init() != 256) {
        return;
    }
    vrx_fx32_clear_flag();
    for (yaw = 1024; yaw < 32768; yaw += 1024) { /* any heading toward +X */
        for (v = 1; v <= 40; v += 13) {
            double e0;
            place(&s, FXM(14), (fx_turn)yaw, v);
            e0 = planar_energy(&s.vehicle);
            if (!vrx_barrier_solve(&s.vehicle, 0)) {
                continue;
            }
            hits++;
            gained += planar_energy(&s.vehicle) > e0 * 1.001 + 1.0;
            through += ref_penetration(&s.vehicle) > 0.02;
            inward += d(s.vehicle.velocity[0]) > v;
        }
    }
    VRX_CHECK(hits > 80, "sweep produces impacts");
    VRX_CHECK(gained == 0, "an impact never adds energy");
    VRX_CHECK(through == 0, "outline ends on or inside the barrier");
    VRX_CHECK(inward == 0, "outward speed never grows");
    VRX_CHECK(!vrx_fx32_saturated(), "impacts never saturate");
}

/* Spec 14 criterion 6: flat out from the grid with the wheel held at any
 * angle, for a minute, the car never gets past the barrier. */
VRX_TEST(test_barrier_contains_car)
{
    vrx_sim_state s;
    int steer, t, contacts = 0;
    double worst = -1e30, top = 0.0;

    if (circuit_init() != 256) {
        return;
    }
    vrx_fx32_clear_flag();
    for (steer = -2048; steer <= 2048; steer += 512) {
        vrx_sim_input in = { VRX_ONE, VRX_ZERO, 0 };
        in.steering = steer;
        vrx_sim_reset(&s);
        for (t = 0; t < 3600; t++) {
            double pen;
            vrx_sim_step(&s, &in);
            contacts += s.barrier_contact;
            pen = ref_penetration(&s.vehicle);
            worst = pen > worst ? pen : worst;
            top = speed(&s.vehicle) > top ? speed(&s.vehicle) : top;
        }
    }
    printf("       containment: worst %.4f m past the line, %d contact ticks, "
           "top speed %.1f m/s\n", worst, contacts, top);
    VRX_CHECK(contacts > 0, "the runs do reach the barrier");
    VRX_CHECK(worst < 0.10, "no outline point ends a tick beyond the barrier");
    VRX_CHECK(top < 40.0, "wall contact never launches the car");
    VRX_CHECK(!vrx_fx32_saturated(), "containment runs never saturate");
}

/* A shallow scrape costs some speed; a head-on hit costs most of it. */
VRX_TEST(test_barrier_glancing_vs_head_on)
{
    vrx_sim_state glance, head;
    vrx_sim_input in = { VRX_ZERO, VRX_ZERO, VRX_ZERO };
    int t;

    if (circuit_init() != 256) {
        return;
    }
    place(&glance, FXM(12), 1820, 20.0);  /* 10 deg to the wall */
    place(&head, FXM(10), 16384, 20.0);   /* square on */
    for (t = 0; t < 60; t++) {
        vrx_sim_step(&glance, &in);
        vrx_sim_step(&head, &in);
    }
    printf("       20 m/s impact, 1 s later: glancing %.2f m/s, head-on %.2f m/s\n",
           speed(&glance.vehicle), speed(&head.vehicle));
    VRX_CHECK(speed(&glance.vehicle) > 12.0, "glancing hit keeps most speed");
    VRX_CHECK(speed(&head.vehicle) < 5.0, "head-on hit stops the car");
}

/* There is no reverse gear, so a car nose-first against the wall must be
 * able to leave under throttle and steering alone. */
VRX_TEST(test_barrier_can_drive_away)
{
    int dir, yaw, stuck = 0, slowest = 0;

    if (circuit_init() != 256) {
        return;
    }
    for (yaw = 12288; yaw <= 20480; yaw += 1024) { /* square on +-22 deg */
        for (dir = -1; dir <= 1; dir += 2) {
            vrx_sim_state s;
            vrx_sim_input in = { VRX_ONE, VRX_ZERO, 0 };
            int t;
            in.steering = dir * 2048;
            place(&s, FXM(10), (fx_turn)yaw, 10.0);
            for (t = 0; t < 1200; t++) {
                vrx_sim_step(&s, &in);
                /* Moving again after the impact (along the wall counts). */
                if (t > 60 && speed(&s.vehicle) > 5.0) {
                    break;
                }
            }
            stuck += t == 1200;
            slowest = t > slowest ? t : slowest;
        }
    }
    printf("       drive-away: %d of 18 stuck, slowest %.1f s\n", stuck,
           slowest / 60.0);
    VRX_CHECK(stuck == 0, "car leaves the wall with throttle + steering");
    VRX_CHECK(slowest < 600, "within 10 s at every angle");
}

/* A car placed far outside comes back to the line in one step. */
VRX_TEST(test_barrier_recovers_from_far_outside)
{
    vrx_sim_state s;
    vrx_sim_input in = { VRX_ZERO, VRX_ZERO, VRX_ZERO };

    if (circuit_init() != 256) {
        return;
    }
    vrx_fx32_clear_flag();
    place(&s, FXM(900), 0, 0.0);
    vrx_sim_step(&s, &in);
    VRX_CHECK(s.barrier_contact == 1, "contact reported");
    VRX_CHECK(ref_penetration(&s.vehicle) < 0.05, "back inside");
    VRX_CHECK(!vrx_fx32_saturated(), "no saturation at 900 m");
    vrx_sim_reset(&s);
    VRX_CHECK(s.barrier_contact == 0, "reset clears the contact flag");
}

VRX_TEST(test_barrier_deterministic)
{
    vrx_sim_state a, b;
    vrx_sim_input in = { VRX_ONE, VRX_ZERO, 700 };
    int t;

    if (circuit_init() != 256) {
        return;
    }
    vrx_sim_reset(&a);
    vrx_sim_reset(&b);
    for (t = 0; t < 1800; t++) {
        vrx_sim_step(&a, &in);
    }
    for (t = 0; t < 1800; t++) {
        vrx_sim_step(&b, &in);
    }
    VRX_CHECK(memcmp(&a, &b, sizeof a) == 0, "repeat run is bit-identical");
}

const vrx_test_case vrx_collision_tests[] = {
    { "geometry: whole circuit edges, spacing, tangents", test_geometry_whole_circuit },
    { "geometry: road surface matches the drawn mesh", test_geometry_surface_matches_mesh },
    { "barrier: query matches double reference", test_barrier_matches_reference },
    { "barrier: query rejections", test_barrier_query_rejects },
    { "barrier: no contact leaves state untouched", test_barrier_inside_is_untouched },
    { "barrier: impact sweep", test_barrier_impact_sweep },
    { "barrier: contains the car (spec 14 criterion 6)", test_barrier_contains_car },
    { "barrier: glancing vs head-on", test_barrier_glancing_vs_head_on },
    { "barrier: car can drive away from the wall", test_barrier_can_drive_away },
    { "barrier: recovers from far outside", test_barrier_recovers_from_far_outside },
    { "barrier: deterministic", test_barrier_deterministic },
};
const int vrx_collision_count = (int)(sizeof(vrx_collision_tests) /
                                      sizeof(vrx_collision_tests[0]));
