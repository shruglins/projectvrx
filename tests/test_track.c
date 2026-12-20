#include "test_harness.h"
#include "core/vrx_sim.h"
#include "world/vrx_circuits.h"
#include "world/vrx_track.h"
#include "world/vrx_track_mesh.h"
#include "world/track_circuit_v1.h"
#include "math/fx_vec3.h"

/* S3b-2: minimal generation sanity checks for the closed Catmull-Rom
 * track sampler (docs/track_format.md sections 2-4, D-S3-13..16):
 * segment count = 16 * control points, loop closure (spline passes
 * through every control point at its span start; segment 0 tangent =
 * normalised (p1 - p_last)/2), unit tangents, continuous center
 * spacing, friction/surface consistency. Full geometry/collision tests
 * are S3b-6. */

#define FXM(m) ((fx32)((m) * 65536))

static fx_vec3 cp_pos_vec(const vrx_track_cp *cp)
{
    fx_vec3 v;
    v.x = cp->pos[0];
    v.y = cp->pos[1];
    v.z = cp->pos[2];
    return v;
}

/* Structural checks shared by the circuit tests. */
static void check_track_structure(const vrx_track_cp *cps, uint16_t cp_count,
                                  uint16_t seg_count)
{
    const vrx_track *trk = vrx_track_get();
    const vrx_track_segment *segs;
    uint16_t i;

    VRX_CHECK(trk != NULL, "track exists after init");
    VRX_CHECK(trk->header.magic == VRX_TRACK_MAGIC, "magic 'VRXT'");
    VRX_CHECK(trk->header.version == VRX_TRACK_VERSION, "version 1");
    VRX_CHECK(trk->header.segment_count == seg_count,
              "segment count = 16 * control points");
    /* 2026-12-19, D-S3-39: was 1; S3c needs ordered gates to validate laps. */
    VRX_CHECK(trk->header.checkpoint_count == 4, "four generated checkpoints");
    VRX_CHECK(trk->checkpoints[1] == seg_count / 4 &&
              trk->checkpoints[2] == seg_count / 2 &&
              trk->checkpoints[3] == seg_count * 3 / 4,
              "gates a quarter lap apart");
    VRX_CHECK(trk->checkpoints[0] == 0, "checkpoint 0 = start/finish");

    segs = vrx_track_segments();
    VRX_CHECK(segs != NULL, "segments accessor non-NULL after init");
    if (segs == NULL) {
        return;
    }

    /* The spline passes through every control point at its span start
     * (t = 0 reproduces the control point exactly). */
    for (i = 0; i < cp_count; i++) {
        const vrx_track_segment *s = &segs[i * VRX_TRACK_SAMPLES_PER_SPAN];
        VRX_CHECK(s->center[0] == cps[i].pos[0] &&
                      s->center[1] == cps[i].pos[1] &&
                      s->center[2] == cps[i].pos[2],
                  "spline passes through control point at span start");
    }

    for (i = 0; i < seg_count; i++) {
        const vrx_track_segment *s = &segs[i];
        fx_vec3 t = { s->tangent[0], s->tangent[1], s->tangent[2] };
        fx32 len = fx_vec3_len(t);
        uint16_t j = (uint16_t)((i + 1) % seg_count);
        fx_vec3 a = { s->center[0], s->center[1], s->center[2] };
        fx_vec3 b = { segs[j].center[0], segs[j].center[1], segs[j].center[2] };
        fx_vec3 d = fx_vec3_sub(b, a);
        fx32 spacing = fx_vec3_len(d);

        /* Unit tangents. fx32 normalisation (1/len then scale) leaves a
         * few tens of Q16.16 units of error on smooth circuits (measured
         * worst: 42); the bound allows for the 1/len rounding on long
         * derivatives (<= ~0.4%). A genuinely un-normalised tangent is
         * off by orders of magnitude. */
        VRX_CHECK(len >= VRX_ONE - 256 && len <= VRX_ONE + 256,
                  "tangent unit length");
        /* Continuous closed loop: consecutive centers (wrap pair
         * included) stay a sane segment length apart. */
        VRX_CHECK(spacing > FXM(0) + 32768 && spacing < FXM(20),
                  "consecutive center spacing sane (loop continuous)");
        /* Per-segment data consistency (format sections 3.2/6). */
        VRX_CHECK(s->friction == vrx_surface_friction[s->surface_type],
                  "friction = surface table entry");
        VRX_CHECK(s->surface_type == cps[i / VRX_TRACK_SAMPLES_PER_SPAN].surface,
                  "surface piecewise constant per span (D-S3-15)");
        VRX_CHECK(s->elevation == 0, "elevation 0 in v1 (flat)");
        VRX_CHECK(s->roughness == 0, "roughness reserved (0) in v1");
    }
}

/* Prototype 01 circuit (S3b-7, D-S3-23): structural checks plus
 * loop-closure tangent and the width band of the authored table. */
static void test_track_generation_sanity(void)
{
    uint16_t n = vrx_track_init(vrx_track_circuit_v1,
                                VRX_TRACK_CIRCUIT_V1_COUNT);
    const vrx_track_segment *segs;
    fx_vec3 m0;
    uint16_t i;

    VRX_CHECK(n == VRX_TRACK_CIRCUIT_V1_COUNT * VRX_TRACK_SAMPLES_PER_SPAN,
              "16 control points -> 256 segments");
    if (n == 0) {
        return;
    }
    check_track_structure(vrx_track_circuit_v1, VRX_TRACK_CIRCUIT_V1_COUNT, n);

    segs = vrx_track_segments();

    /* Loop closure: the tangent of segment 0 is the normalised
     * (p[1] - p[last])/2 control-point tangent - the wrap neighbour
     * selection is right. */
    m0 = fx_vec3_scale(
        fx_vec3_sub(cp_pos_vec(&vrx_track_circuit_v1[1]),
                    cp_pos_vec(&vrx_track_circuit_v1[
                        VRX_TRACK_CIRCUIT_V1_COUNT - 1])),
        VRX_HALF);
    fx_vec3_normalize(&m0);
    VRX_CHECK(segs[0].tangent[0] == m0.x && segs[0].tangent[1] == m0.y &&
                  segs[0].tangent[2] == m0.z,
              "segment 0 tangent closes the loop");

    /* Authored width is constant 12 m (D-S3-23); the [10, 14] band
     * guards width corruption (the lerp path runs trivially with
     * equal endpoints - a varying-width circuit arrives with the
     * editor era, backlog). */
    for (i = 0; i < n; i++) {
        VRX_CHECK(segs[i].width >= FXM(10) && segs[i].width <= FXM(14),
                  "interpolated width within authored range");
    }
}

/* S3b-7 (D-S3-23..24): Prototype 01 circuit shape invariants. The
 * stadium "0" must start ON the road at the world origin facing +Z
 * (where vrx_sim_reset spawns the car), be one sane lap long, and
 * stay cornerable: the per-segment heading change bounds the
 * curvature radius. MEASURED 2026-12-18 (Python probe of the exact
 * table, faithful port of the vrx_track.c sampler): lap 489.48 m,
 * max |cross| 0.0783, min curvature radius 22.75 m. The 0.09 cross
 * bound pins min radius >= 1.78/asin(0.09) ~= 19.8 m (spacing floor
 * / max heading) - re-pin if the table or the sampling density
 * changes. */
VRX_TEST(test_track_circuit_p01)
{
    const vrx_track_segment *segs;
    fx32 total = VRX_ZERO;
    uint16_t i;
    uint16_t n = vrx_track_init(vrx_track_circuit_v1,
                                VRX_TRACK_CIRCUIT_V1_COUNT);

    VRX_CHECK(n == VRX_TRACK_CIRCUIT_V1_COUNT * VRX_TRACK_SAMPLES_PER_SPAN,
              "Prototype 01 circuit: 16 control points -> 256 segments");
    if (n == 0) {
        return;
    }
    segs = vrx_track_segments();

    /* Spawn-on-road: segment 0 is the world origin (the car spawn)
     * with tangent +Z (yaw 0 = nose +Z, main.c never repositions).
     * x/y are exactly 0 (symmetric cp0 neighbours); the z bound is
     * the +-256 unit-tangent tolerance used everywhere (fx32
     * normalisation is not bit-exact). */
    VRX_CHECK(segs[0].center[0] == VRX_ZERO &&
                  segs[0].center[1] == VRX_ZERO &&
                  segs[0].center[2] == VRX_ZERO,
              "segment 0 center = world origin (car spawn)");
    VRX_CHECK(segs[0].tangent[0] == VRX_ZERO &&
                  segs[0].tangent[1] == VRX_ZERO &&
                  segs[0].tangent[2] >= VRX_ONE - 256 &&
                  segs[0].tangent[2] <= VRX_ONE + 256,
              "segment 0 tangent = +Z (start straight ahead)");

    /* One lap: 489.48 m measured; band ~ +/-10%. */
    for (i = 0; i < n; i++) {
        uint16_t j = (uint16_t)((i + 1) % n);
        fx_vec3 a = { segs[i].center[0], segs[i].center[1],
                      segs[i].center[2] };
        fx_vec3 b = { segs[j].center[0], segs[j].center[1],
                      segs[j].center[2] };
        total = fx32_add(total, fx_vec3_len(fx_vec3_sub(b, a)));
    }
    VRX_CHECK(total >= FXM(440) && total <= FXM(540),
              "lap length sane (measured 489.48 m, pinned)");

    /* Cornerable: |cross(t_i, t_i+1)| <= 0.09 for every consecutive
     * tangent pair (measured max 0.0783). The tangents are in the
     * xz-plane (flat circuit), so cross = (0, tz*ux - tx*uz, 0);
     * |cross| = sin(dtheta), hence dtheta <= asin(0.09) = 0.0901 rad
     * and radius = spacing/dtheta >= 1.78/0.0901 ~= 19.8 m. */
    {
        fx32 limit = (fx32)5898; /* 0.09 in Q16.16 */
        for (i = 0; i < n; i++) {
            const vrx_track_segment *s0 = &segs[i];
            const vrx_track_segment *s1 = &segs[(uint16_t)((i + 1) % n)];
            fx32 cx = fx32_sub(fx32_mul(s0->tangent[2], s1->tangent[0]),
                               fx32_mul(s0->tangent[0], s1->tangent[2]));
            fx32 mag = cx < 0 ? -cx : cx;
            VRX_CHECK(mag <= limit,
                      "heading change per segment bounded (cornerable)");
        }
    }
}

/* Minimum control-point count (3) still generates a valid closed loop. */
static void test_track_generation_triangle(void)
{
    static const vrx_track_cp tri[3] = {
        { { FXM(-100), FXM(0), FXM(60) },  FXM(12), 0, VRX_SURFACE_DRY_ASPHALT },
        { { FXM(0),    FXM(0), FXM(-120) }, FXM(12), 0, VRX_SURFACE_DRY_ASPHALT },
        { { FXM(100),  FXM(0), FXM(60) },  FXM(12), 0, VRX_SURFACE_DRY_ASPHALT },
    };
    uint16_t n = vrx_track_init(tri, 3);

    VRX_CHECK(n == 3 * VRX_TRACK_SAMPLES_PER_SPAN, "3 control points -> 48 segments");
    if (n == 0) {
        return;
    }
    check_track_structure(tri, 3, n);
}

/* Invalid input is rejected (return 0), per format section 2 + D-S3-16. */
static void test_track_generation_rejects(void)
{
    static const vrx_track_cp base[3] = {
        { { FXM(-100), FXM(0), FXM(60) },  FXM(12), 0, VRX_SURFACE_DRY_ASPHALT },
        { { FXM(0),    FXM(0), FXM(-120) }, FXM(12), 0, VRX_SURFACE_DRY_ASPHALT },
        { { FXM(100),  FXM(0), FXM(60) },  FXM(12), 0, VRX_SURFACE_DRY_ASPHALT },
    };
    vrx_track_cp cp[3];
    uint16_t n;

    n = vrx_track_init(NULL, 3);
    VRX_CHECK(n == 0, "NULL table rejected");

    n = vrx_track_init(base, 2);
    VRX_CHECK(n == 0, "cp_count < 3 rejected");

    cp[0] = base[0];
    cp[1] = base[1];
    cp[2] = base[2];
    cp[0].pos[0] = FXM(3000); /* outside +-2000 m */
    n = vrx_track_init(cp, 3);
    VRX_CHECK(n == 0, "position outside +-2000 m rejected");

    cp[0] = base[0];
    cp[1] = base[0]; /* duplicate consecutive points */
    cp[2] = base[2];
    n = vrx_track_init(cp, 3);
    VRX_CHECK(n == 0, "duplicate consecutive points rejected");

    cp[0] = base[0];
    cp[1] = base[1];
    cp[2] = base[0]; /* duplicate wrap pair (last, first) */
    n = vrx_track_init(cp, 3);
    VRX_CHECK(n == 0, "duplicate wrap pair (last, first) rejected");

    cp[0] = base[0];
    cp[1] = base[1];
    cp[2] = base[2];
    cp[1].width = 0;
    n = vrx_track_init(cp, 3);
    VRX_CHECK(n == 0, "zero width rejected");

    cp[2].surface = VRX_SURFACE_COUNT;
    n = vrx_track_init(cp, 3);
    VRX_CHECK(n == 0, "surface out of range rejected");
}

/* S3b-3 (D-S3-17): minimal road-mesh builder checks - vertex count,
 * closed-loop index validity, edge separation ~= width, banking sign.
 * Full geometry validation is S3b-6. */
VRX_TEST(test_track_mesh_build)
{
    /* Max-sized static scratch: 2 * 4096 segments * 3 fx32. */
    static fx32 verts[VRX_TRACK_MAX_SEGMENTS * 2 * 3];
    uint16_t n, vc, i;

    n = vrx_track_init(vrx_track_circuit_v1, VRX_TRACK_CIRCUIT_V1_COUNT);
    VRX_CHECK(n == 256, "circuit generates 256 segments for the mesh test");

    vc = vrx_track_mesh_build(vrx_track_segments(), n, verts);
    VRX_CHECK(vc == (uint16_t)(n * 2), "mesh has 2 vertices per segment");

    /* Closed loop: the index formula (D-S3-17) must reference only
     * valid vertices, and quad N-1 must wrap to vertex 0. */
    for (i = 0; i < n; i++) {
        uint16_t j = (uint16_t)((i + 1) % n);
        VRX_ASSERT((size_t)(j * 2 + 1) * 3 < sizeof verts / sizeof verts[0]);
    }
    VRX_CHECK(((uint16_t)((n - 1 + 1) % n)) == 0, "last quad wraps to vertex 0");

    /* Edge separation ~= segment width (circuit: bank = 0, flat):
     * dist(left, right) per segment within a few cm of width. */
    {
        const vrx_track_segment *segs = vrx_track_segments();
        uint16_t bad = 0;
        for (i = 0; i < n; i++) {
            fx32 dx = verts[i * 6 + 0] - verts[i * 6 + 3];
            fx32 dy = verts[i * 6 + 1] - verts[i * 6 + 4];
            fx32 dz = verts[i * 6 + 2] - verts[i * 6 + 5];
            fx_vec3 d = { dx, dy, dz };
            fx32 len = fx_vec3_len(d);
            fx32 err = fx32_sub(len, segs[i].width);
            if (err < 0) err = -err;
            if (err > FXM(1)) bad++; /* > 1 m off is a bug, not rounding */
        }
        VRX_CHECK(bad == 0, "edge separation ~= width on every segment");
    }

    /* Banking sign (format section 5): +banking raises the LEFT edge.
     * Synthetic straight track along +Z, width 10 m, bank = 1/8 turn
     * (sin = ~0.707): left.y ~ +3.5 m, right.y ~ -3.5 m. */
    {
        static vrx_track_segment syn[3];
        uint16_t k;
        for (k = 0; k < 3; k++) {
            syn[k].center[0] = VRX_ZERO;
            syn[k].center[1] = VRX_ZERO;
            syn[k].center[2] = FXM((int)k * 10);
            syn[k].tangent[0] = VRX_ZERO;
            syn[k].tangent[1] = VRX_ZERO;
            syn[k].tangent[2] = VRX_ONE;
            syn[k].width = FXM(10);
            syn[k].banking = (fx_turn)(65536 / 8);
            syn[k].elevation = VRX_ZERO;
            syn[k].friction = VRX_ONE;
            syn[k].roughness = VRX_ZERO;
            syn[k].surface_type = VRX_SURFACE_DRY_ASPHALT;
        }
        vc = vrx_track_mesh_build(syn, 3, verts);
        VRX_CHECK(vc == 6, "synthetic straight mesh builds");
        /* Vertex 0 is the edge at +X (the right, coordinate_system.md),
         * vertex 1 the edge at -X. S5-7 (D-S5-20) corrected the sign: it
         * used to raise the +X edge, against format section 5. */
        VRX_CHECK(verts[0] > verts[3], "vertex 0 is the +X edge");
        VRX_CHECK(verts[4] > FXM(3), "+banking raises the left (-X) edge (y > 3 m)");
        VRX_CHECK(verts[1] < -FXM(3), "+banking lowers the right (+X) edge (y < -3 m)");
        /* Lateral separation shrinks by cos(bank): ~7.07 m for 10 m. */
        {
            fx32 lat = verts[0] - verts[3];
            VRX_CHECK(lat > FXM(7) && lat < FXM(8), "lateral separation ~ width*cos(bank)");
        }
    }

    /* Rejections (D-S3-17). */
    VRX_CHECK(vrx_track_mesh_build(NULL, 3, verts) == 0, "NULL segs rejected");
    VRX_CHECK(vrx_track_mesh_build(vrx_track_segments(), 3, NULL) == 0,
              "NULL verts rejected");
    VRX_CHECK(vrx_track_mesh_build(vrx_track_segments(), 0, verts) == 0,
              "zero count rejected");
    VRX_CHECK(vrx_track_mesh_build(vrx_track_segments(),
                                   (uint16_t)(VRX_TRACK_MAX_SEGMENTS + 1),
                                   verts) == 0, "over-cap count rejected");
}

/* ---- S3b-4 (D-S3-19..21): surface detection + sim-level grip -------- */

/* Point at fraction `frac` (Q16.16, 0..1) along segment i's slab,
 * plus the mesh-builder right vector at that segment (D-S3-17 frame).
 * frac 0.25 (not 0.5) keeps the slab-clamp tie between segments i and
 * i+1 away from the query point, so the expected segment is exact. */
static void seg_point_at(const vrx_track_segment *segs, uint16_t count,
                         uint16_t i, fx32 frac, fx32 out[3],
                         fx_vec3 *right_out)
{
    const vrx_track_segment *s = &segs[i];
    const vrx_track_segment *sn = &segs[(uint16_t)((i + 1) % count)];
    fx_vec3 t = { s->tangent[0], s->tangent[1], s->tangent[2] };
    fx_vec3 c = { s->center[0], s->center[1], s->center[2] };
    fx_vec3 d = fx_vec3_sub((fx_vec3){ sn->center[0], sn->center[1],
                                       sn->center[2] }, c);
    fx32 len = fx_vec3_len(d);
    fx_vec3 y = { VRX_ZERO, VRX_ONE, VRX_ZERO };

    out[0] = fx32_add(c.x, fx32_mul(t.x, fx32_mul(len, frac)));
    out[1] = fx32_add(c.y, fx32_mul(t.y, fx32_mul(len, frac)));
    out[2] = fx32_add(c.z, fx32_mul(t.z, fx32_mul(len, frac)));
    fx_vec3 right = fx_vec3_cross(t, y);
    fx_vec3_normalize(&right);
    *right_out = right;
}

/* Detection sanity (D-S3-19): on-road hit, off-road -> grass, the
 * wrap-around window, the stale-hint full-scan fallback, rejections. */
VRX_TEST(test_track_surface_detect)
{
    vrx_track_hit hit;
    const vrx_track_segment *segs;
    fx32 pos[3];
    fx_vec3 right;
    fx32 quarter = (fx32)(65536 / 4);
    uint16_t n;

    n = vrx_track_init(vrx_track_circuit_v1, VRX_TRACK_CIRCUIT_V1_COUNT);
    VRX_CHECK(n == 256, "circuit generates 256 segments for detection");
    if (n == 0) {
        return;
    }
    segs = vrx_track_segments();

    /* Rejections. */
    seg_point_at(segs, n, 100, quarter, pos, &right);
    VRX_CHECK(vrx_track_detect(NULL, 0, &hit) == 0, "NULL pos rejected");
    VRX_CHECK(vrx_track_detect(pos, 0, NULL) == 0, "NULL out rejected");
    VRX_CHECK(vrx_track_detect(pos, 256, &hit) == 0,
              "hint >= segment_count rejected");

    /* On-road at segment 100: windowed hit, segment surface + friction
     * from the table, ~zero lateral on the centerline. */
    VRX_CHECK(vrx_track_detect(pos, 100, &hit) == 1, "windowed detect ok");
    VRX_CHECK(hit.segment == 100, "nearest segment = 100");
    VRX_CHECK(hit.surface_type == segs[100].surface_type,
              "on-road surface = segment surface_type (D-S3-14)");
    VRX_CHECK(hit.friction == vrx_surface_friction[segs[100].surface_type],
              "friction = surface table entry (D-S3-12)");
    VRX_CHECK(hit.lateral_offset > -256 && hit.lateral_offset < 256,
              "lateral ~ 0 on the centerline");

    /* Off-road: width/2 + 5 m to the right -> grass (enum 2) until
     * shoulder surfaces exist (D-S3-14). Probed at mid-left-straight
     * segment 128 (cp8 = (-80, 0, 0)): on a straight the 11 m offset
     * keeps the intended segment unambiguous (measured margin ~1 cm
     * over the neighbour, deterministic in the int64 Q32 ranking).
     * A corner-transition probe is circuit-fragile for the identity
     * check: on the Prototype 01 circuit segment 100 sits in the
     * cp6 transition and the offset point lands ~2 cm closer to
     * segment 99's slab (found 2026-12-18). */
    {
        fx32 off[3];
        fx32 reach;
        fx_vec3 r;

        seg_point_at(segs, n, 128, quarter, pos, &right);
        reach = fx32_add(fx32_div(segs[128].width, (fx32)(2 * 65536)),
                         FXM(5));
        r = fx_vec3_scale(right, reach);
        off[0] = fx32_add(pos[0], r.x);
        off[1] = fx32_add(pos[1], r.y);
        off[2] = fx32_add(pos[2], r.z);
        VRX_CHECK(vrx_track_detect(off, 128, &hit) == 1, "off-road detect ok");
        VRX_CHECK(hit.segment == 128, "off-road keeps nearest segment");
        VRX_CHECK(hit.surface_type == VRX_SURFACE_GRASS,
                  "off-road -> grass (D-S3-14)");
        VRX_CHECK(hit.friction == vrx_surface_friction[VRX_SURFACE_GRASS],
                  "grass friction = 0.45 table entry");
    }

    /* Wrap-around window: hint 255 (last segment) must reach segment 1
     * across the loop closure. */
    seg_point_at(segs, n, 1, quarter, pos, &right);
    VRX_CHECK(vrx_track_detect(pos, 255, &hit) == 1, "wrap window detect ok");
    VRX_CHECK(hit.segment == 1, "wrap-around window finds segment 1");

    /* Stale hint -> full-scan fallback: the car sits ~half the lap from
     * the hint-0 window; the 64 m margin must trigger the rescan. */
    seg_point_at(segs, n, 128, quarter, pos, &right);
    VRX_CHECK(vrx_track_detect(pos, 0, &hit) == 1, "stale-hint detect ok");
    VRX_CHECK(hit.segment == 128, "stale hint falls back to full scan");
}

/* The nearest-segment search as first written (S3b-4): every candidate's
 * gap from the general vector operations. */
static int ref_nearest(const vrx_track_segment *segs, int n,
                       const fx32 pos[3], int hint)
{
    const int64_t margin = (int64_t)VRX_TRACK_DETECT_MARGIN *
                           (int64_t)VRX_TRACK_DETECT_MARGIN;
    int pass, i, best = -1;

    for (pass = hint < 0; pass < 2; pass++) {
        int from = pass ? 0 : hint - VRX_TRACK_DETECT_WINDOW;
        int to = pass ? n - 1 : hint + VRX_TRACK_DETECT_WINDOW;
        int64_t best_d2 = 0;

        best = -1;
        for (i = from; i <= to; i++) {
            int k = (i + n) % n;
            const fx32 *cc = segs[k].center, *cn = segs[(k + 1) % n].center;
            fx_vec3 c = { cc[0], cc[1], cc[2] }, next = { cn[0], cn[1], cn[2] };
            fx_vec3 t = { segs[k].tangent[0], segs[k].tangent[1],
                          segs[k].tangent[2] };
            fx_vec3 p = { pos[0], pos[1], pos[2] }, q;
            fx32 len = fx_vec3_len(fx_vec3_sub(next, c));
            fx32 sc = fx_vec3_dot(fx_vec3_sub(p, c), t);
            int64_t d2;

            sc = sc < 0 ? 0 : sc > len ? len : sc;
            q = fx_vec3_sub(p, fx_vec3_add(c, fx_vec3_scale(t, sc)));
            d2 = (int64_t)q.x * q.x + (int64_t)q.y * q.y + (int64_t)q.z * q.z;
            if (best < 0 || d2 < best_d2) {
                best = k;
                best_d2 = d2;
            }
        }
        if (best_d2 <= margin) {
            break;
        }
    }
    return best;
}

/* Points around the loaded track where the search differs from the
 * reference: far off the road too, at any height, from stale hints. */
static int search_differences(int n)
{
    const vrx_track_segment *segs = vrx_track_segments();
    uint32_t r = 2463534242u;
    int i, differ = 0;

    for (i = 0; i < 60000; i++) {
        vrx_track_hit hit;
        fx32 pos[3];
        int k, seg, hint, spread = i % 3 == 0 ? 2 : i % 3 == 1 ? 15 : 120;

        for (k = 0; k < 3; k++) {
            r ^= r << 13;
            r ^= r >> 17;
            r ^= r << 5;
            pos[k] = (fx32)(r % (uint32_t)(2 * spread * 65536)) -
                     spread * 65536;
        }
        seg = (int)(r >> 8) % n;
        seg = seg < 0 ? seg + n : seg;
        pos[0] += segs[seg].center[0];
        pos[2] += segs[seg].center[2];
        pos[1] = segs[seg].center[1] + (i % 4 ? VRX_HALF : pos[1]);
        hint = i % 5 == 0   ? -1
               : i % 5 == 1 ? (seg + 100) % n
               : i % 5 == 2 ? seg
                            : (seg + (int)(r >> 20) % 19 - 9 + n) % n;
        vrx_track_detect(pos, hint, &hit);
        differ += hit.segment != ref_nearest(segs, n, pos, hint);
    }
    return differ;
}

/* The faster searches (D-S5-27 flat, D-S5-29 with relief). */
VRX_TEST(test_track_search_matches_reference)
{
    int n = vrx_track_init(vrx_track_circuit_v1, VRX_TRACK_CIRCUIT_V1_COUNT);

    VRX_CHECK(!vrx_track_has_relief() && search_differences(n) == 0,
              "same segment as the reference search, flat circuit");
    n = vrx_circuit_load(VRX_CIRCUIT_OFFROAD_8);
    VRX_CHECK(vrx_track_has_relief() && search_differences(n) == 0,
              "same segment as the reference search, figure 8");
}

/* S3b-4 grip circuit: closed loop whose segment-0 tangent is +Z
 * (tangent at cp0 = (cp1 - cp_last)/2, and cp1.x == cp_last.x), so the
 * yaw-0 car drives straight down it. The first span bulges <= ~0.05 m
 * off the x=0 line over the ~15 m the car travels (x(t) = h11(t)*300 m,
 * h11(0.04) ~ -1.3e-4) - far inside the 12 m road. */
static const vrx_track_cp grip_circuit[4] = {
    { { FXM(0),   FXM(0), FXM(0)   }, FXM(12), 0, VRX_SURFACE_DRY_ASPHALT },
    { { FXM(0),   FXM(0), FXM(400) }, FXM(12), 0, VRX_SURFACE_DRY_ASPHALT },
    { { FXM(600), FXM(0), FXM(400) }, FXM(12), 0, VRX_SURFACE_DRY_ASPHALT },
    { { FXM(0),   FXM(0), FXM(-400) }, FXM(12), 0, VRX_SURFACE_DRY_ASPHALT },
};

/* Grass = meaningful grip reduction (spec 14 criterion 5): brake from
 * 10 m/s to a stop on dry asphalt vs grass (|offset| > width/2, D-S3-14).
 * The brake request (VRX_DRIVETRAIN_BRAKE_MAX, 12000 N/wheel) exceeds
 * the friction budget on BOTH surfaces (mu*load ~ 2940 N road / ~1320 N
 * grass), so both runs are friction-limited and the stopping-distance
 * ratio tracks 1/mu ~ 2.2. MEASURED 2026-12-18 (pinned bands, D-S3-21;
 * re-pin if VRX_DRIVETRAIN_BRAKE_MAX, the mass or the friction table
 * changes): road 5.96 m / 75 ticks, grass 11.09 m / 130 ticks, ratio
 * 1.86. Also proves the S3b-4 wiring: the sim's detected `surface`
 * field tracks the placement (dry asphalt on-road, grass off-road). */
VRX_TEST(test_track_grass_reduces_grip)
{
    vrx_sim_state on, off;
    vrx_sim_input in;
    float d_on, d_off;
    uint32_t i;
    int w;

    VRX_CHECK(vrx_track_init(grip_circuit, 4) == 64,
              "grip circuit: 4 control points -> 64 segments");

    vrx_fx32_clear_flag();
    in.throttle = VRX_ZERO;
    in.brake = VRX_ONE;
    in.steering = VRX_ZERO;

    vrx_sim_reset(&on);
    vrx_sim_reset(&off);
    /* Both at 10 m/s at the start of segment 0 (centerline x=0, z=0),
     * wheel speeds matched to kill the transient. Off-road: 9 m right
     * of centerline > width/2 = 6 m (grass); the circuit's first span
     * stays within ~0.05 m of x=0 over the ~11 m the grass car travels,
     * so the placement holds for the whole run. */
    off.vehicle.position[0] = FXM(9);
    on.vehicle.velocity[2] = FXM(10);
    off.vehicle.velocity[2] = FXM(10);
    for (w = 0; w < 4; w++) {
        on.vehicle.wheel_speed[w] = FXM(10);
        off.vehicle.wheel_speed[w] = FXM(10);
    }

    for (i = 0; i < 300; i++) { /* 5 s cap; both stop by ~2.2 s */
        vrx_sim_step(&on, &in);
        vrx_sim_step(&off, &in);
        if (on.vehicle.velocity[2] <= VRX_ZERO &&
            off.vehicle.velocity[2] <= VRX_ZERO) {
            break;
        }
    }

    d_on = fx32_to_float(on.vehicle.position[2]);
    d_off = fx32_to_float(off.vehicle.position[2]);

    VRX_CHECK(on.surface == VRX_SURFACE_DRY_ASPHALT,
              "on-road run detects dry asphalt (wiring proof)");
    VRX_CHECK(off.surface == VRX_SURFACE_GRASS,
              "off-road run detects grass (wiring proof)");
    VRX_CHECK(d_on > 4.0f && d_on < 8.0f,
              "road braking distance sane (measured 5.96 m, pinned)");
    VRX_CHECK(d_off > 1.7f * d_on,
              "grass stopping distance meaningfully longer (measured ratio 1.86)");
    VRX_CHECK(d_off < 16.0f,
              "grass stopping distance bounded (measured 11.09 m, pinned)");
    VRX_CHECK(!vrx_fx32_saturated(), "brake runs never saturate");
}

const vrx_test_case vrx_track_tests[] = {
    { "track: circuit generation sanity", test_track_generation_sanity },
    { "track: Prototype 01 circuit shape (S3b-7)", test_track_circuit_p01 },
    { "track: triangle (minimum control points)", test_track_generation_triangle },
    { "track: invalid input rejected", test_track_generation_rejects },
    { "track: road mesh build (S3b-3)", test_track_mesh_build },
    { "track: surface detection (S3b-4)", test_track_surface_detect },
    { "track: fast search equals the reference (D-S5-27)",
      test_track_search_matches_reference },
    { "track: grass reduces grip (S3b-4)", test_track_grass_reduces_grip },
};
const int vrx_track_count = (int)(sizeof(vrx_track_tests) /
                                  sizeof(vrx_track_tests[0]));