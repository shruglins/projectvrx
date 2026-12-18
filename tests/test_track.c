#include "test_harness.h"
#include "world/vrx_track.h"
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

const vrx_test_case vrx_track_tests[] = {
    { "track: provisional circuit generation sanity", test_track_generation_sanity },
    { "track: triangle (minimum control points)", test_track_generation_triangle },
    { "track: invalid input rejected", test_track_generation_rejects },
};
const int vrx_track_count = (int)(sizeof(vrx_track_tests) /
                                  sizeof(vrx_track_tests[0]));