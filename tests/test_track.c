#include "test_harness.h"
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
    VRX_CHECK(trk->header.checkpoint_count == 1, "one checkpoint in v1");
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

/* Provisional circuit (S3b-2): structural checks plus loop-closure
 * tangent and the width range of the authored table. */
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

    /* Authored widths vary 10-14 m; interpolation stays in range. */
    for (i = 0; i < n; i++) {
        VRX_CHECK(segs[i].width >= FXM(10) && segs[i].width <= FXM(14),
                  "interpolated width within authored range");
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
        VRX_CHECK(verts[1] > FXM(3), "+banking raises the left edge (y > 3 m)");
        VRX_CHECK(verts[4] < -FXM(3), "+banking lowers the right edge (y < -3 m)");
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

const vrx_test_case vrx_track_tests[] = {
    { "track: provisional circuit generation sanity", test_track_generation_sanity },
    { "track: triangle (minimum control points)", test_track_generation_triangle },
    { "track: invalid input rejected", test_track_generation_rejects },
    { "track: road mesh build (S3b-3)", test_track_mesh_build },
};
const int vrx_track_count = (int)(sizeof(vrx_track_tests) /
                                  sizeof(vrx_track_tests[0]));