/* Suite 17: fixed-point camera, projection and quad list (S4-4), against the
 * float camera and float geometry. */

#include "test_harness.h"

#include <math.h>
#include <string.h>

#include "core/vrx_determinism.h"
#include "graphics/vrx_camera.h"
#include "graphics/vrx_camera_fx.h"
#include "graphics/vrx_quads.h"
#include "graphics/vrx_road_quads.h"
#include "world/track_circuit_v1.h"
#include "world/vrx_track.h"

static uint32_t g_seed;

static uint32_t rnd(void)
{
    g_seed ^= g_seed << 13;
    g_seed ^= g_seed >> 17;
    g_seed ^= g_seed << 5;
    return g_seed;
}

/* lo..hi metres, Q16.16 */
static fx32 rnd_m(int lo, int hi)
{
    return lo * VRX_ONE + (fx32)(rnd() % ((uint32_t)(hi - lo) * 65536u));
}

static float max_diff(const fx32 a[3], const fx32 b[3], float worst)
{
    int i;
    for (i = 0; i < 3; i++) {
        worst = fmaxf(worst, fabsf(fx32_to_float(a[i] - b[i])));
    }
    return worst;
}

/* The float camera for the scripted run (hard driving, spins, barrier), then
 * one lap with the test driver. */
VRX_TEST(quads_camera_matches_float)
{
    vrx_sim_state sim;
    vrx_sim_input in;
    vrx_chase_camera ref;
    vrx_chase_camera_fx cam;
    vrx_render_scene want, got;
    float pos = 0.0f, target = 0.0f;
    int run;
    uint32_t t;

    vrx_track_init(vrx_track_circuit_v1, VRX_TRACK_CIRCUIT_V1_COUNT);
    vrx_chase_camera_reset(&ref);
    vrx_chase_camera_fx_reset(&cam);
    memset(&want, 0, sizeof want);
    memset(&got, 0, sizeof got);
    for (run = 0; run < 2; run++) {
        vrx_sim_reset(&sim); /* the second time both cameras must snap */
        for (t = 0; t < 2800; t++) {
            if (run == 0) {
                vrx_determinism_input(t, &in);
            } else {
                vrx_determinism_drive(&sim, &in);
            }
            vrx_sim_step(&sim, &in);
            if (t % 5 == 3) {
                continue; /* skipped ticks are caught up */
            }
            vrx_chase_camera_update(&ref, &sim, &want);
            vrx_chase_camera_fx_update(&cam, &sim, &got);
            pos = max_diff(want.camera_position, got.camera_position, pos);
            target = max_diff(want.camera_target, got.camera_target, target);
        }
    }
    printf("    camera %.4f m, target %.4f m from the float camera\n",
           (double)pos, (double)target);
    VRX_CHECK(pos < 0.02f && target < 0.02f, "within 2 cm all the way");
    VRX_CHECK(got.camera_look_at == 1 && got.camera_follow == 0,
              "look-at camera");

    sim.vehicle.position[0] += 50 * VRX_ONE;
    vrx_chase_camera_update(&ref, &sim, &want);
    vrx_chase_camera_fx_update(&cam, &sim, &got);
    VRX_CHECK(max_diff(want.camera_position, got.camera_position, 0.0f) <
                  0.02f, "both snap after a jump");
}

/* Random camera a few metres above a point of the world, looking roughly
 * level at something 5-30 m away. */
static void random_camera(vrx_render_scene *s)
{
    memset(s, 0, sizeof *s);
    s->camera_look_at = 1;
    s->camera_position[0] = rnd_m(-500, 500);
    s->camera_position[1] = rnd_m(1, 6);
    s->camera_position[2] = rnd_m(-500, 500);
    s->camera_target[0] = s->camera_position[0] + rnd_m(-20, 20);
    s->camera_target[1] = rnd_m(0, 4);
    s->camera_target[2] = s->camera_position[2] +
                          (rnd() & 1 ? rnd_m(5, 20) : rnd_m(-20, -5));
}

typedef struct fview {
    float pos[3], sy, cy, sp, cp;
} fview;

static void fview_set(fview *v, const vrx_render_scene *s)
{
    float d[3], yaw, pitch;
    int i;
    for (i = 0; i < 3; i++) {
        v->pos[i] = fx32_to_float(s->camera_position[i]);
        d[i] = fx32_to_float(s->camera_target[i] - s->camera_position[i]);
    }
    yaw = atan2f(d[0], d[2]);
    pitch = atan2f(d[1], sqrtf(d[0] * d[0] + d[2] * d[2]));
    v->sy = sinf(yaw);
    v->cy = cosf(yaw);
    v->sp = sinf(pitch);
    v->cp = cosf(pitch);
}

static void fview_point(const fview *v, const fx32 p[3], float out[3])
{
    float x = fx32_to_float(p[0]) - v->pos[0];
    float y = fx32_to_float(p[1]) - v->pos[1];
    float z = fx32_to_float(p[2]) - v->pos[2];
    float ahead = x * v->sy + z * v->cy;
    out[0] = x * v->cy - z * v->sy;
    out[1] = y * v->cp - ahead * v->sp;
    out[2] = y * v->sp + ahead * v->cp;
}

VRX_TEST(quads_projection_matches_float)
{
    int i, tested = 0, off = 0, wrong_code = 0;
    float worst = 0.0f;

    g_seed = 12345u;
    for (i = 0; i < 200000; i++) {
        vrx_render_scene s;
        vrx_view view;
        fview fv;
        vrx_view_vertex v;
        fx32 p[3];
        float f[3], sx, sy, e;

        random_camera(&s);
        vrx_view_set(&view, &s);
        fview_set(&fv, &s);
        p[0] = s.camera_position[0] + rnd_m(-120, 120);
        p[1] = rnd_m(-1, 8);
        p[2] = s.camera_position[2] + rnd_m(-120, 120);
        vrx_view_point(&view, p[0], p[1], p[2], &v);
        fview_point(&fv, p, f);
        if (f[2] < 2.0f || fabsf(f[0]) > 3.9f * f[2] ||
            fabsf(f[1]) > 3.9f * f[2]) {
            /* Behind or beyond the guard band: must ask for clipping. */
            if (f[2] < 0.49f || fabsf(f[0]) > 4.1f * f[2] ||
                fabsf(f[1]) > 4.1f * f[2]) {
                wrong_code += !(v.code & VRX_CODE_CLIP);
            }
            continue;
        }
        tested++;
        wrong_code += (v.code & VRX_CODE_CLIP) != 0;
        sx = 160.0f + f[0] / f[2] * 160.0f;
        sy = 112.0f - f[1] / f[2] * 160.0f;
        /* On-screen points must not carry an off-screen code. */
        if (sx > 0.5f && sx < 319.5f && sy > 0.5f && sy < 223.5f) {
            wrong_code += v.code != 0;
        }
        e = fmaxf(fabsf((float)v.sx - sx), fabsf((float)v.sy - sy));
        worst = fmaxf(worst, e);
        off += e > 1.0f;
    }
    printf("    %d points, worst %.2f px (rounding alone is 0.50)\n", tested,
           (double)worst);
    VRX_CHECK(tested > 20000, "enough points in view");
    VRX_CHECK(off == 0, "every point within 1 px of the float projection");
    VRX_CHECK(wrong_code == 0, "outcodes are right");
}

VRX_TEST(quads_horizon_matches_float)
{
    int i, off = 0;

    g_seed = 777u;
    for (i = 0; i < 2000; i++) {
        vrx_render_scene s;
        vrx_view view;
        fview fv;
        float row;

        random_camera(&s);
        vrx_view_set(&view, &s);
        fview_set(&fv, &s);
        row = 112.0f + fv.sp / fv.cp * 160.0f;
        row = row < 0.0f ? 0.0f : row > 224.0f ? 224.0f : row;
        off += fabsf((float)vrx_view_horizon(&view) - row) > 1.1f;
    }
    VRX_CHECK(off == 0, "horizon row within a pixel");
}

/* Inside a convex screen quad, either winding, repeated corners allowed. The
 * box test is for quads seen edge-on: every point of their line is "inside". */
static int covers(const vrx_quad *q, float x, float y)
{
    int i, pos = 0, neg = 0, left = 0, right = 0;
    for (i = 0; i < 4; i++) {
        const int16_t *a = q->v[i], *b = q->v[(i + 1) & 3];
        float c = (float)(b[0] - a[0]) * (y - (float)a[1]) -
                  (float)(b[1] - a[1]) * (x - (float)a[0]);
        pos |= c > 0.0f;
        neg |= c < 0.0f;
        left |= (float)a[0] <= x;
        right |= (float)a[0] >= x;
    }
    return !(pos && neg) && left && right;
}

/* Does the ray through pixel (x, y) hit the parallelogram o + u e + v g in
 * front of the near plane? Everything in view space. */
static int ray_hits(const float o[3], const float e[3], const float g[3],
                    float x, float y)
{
    float d[3], n[3], h[3], t, den, u, v, ee, gg, eg, he, hg;
    int i;

    d[0] = (x - 160.0f) / 160.0f;
    d[1] = (112.0f - y) / 160.0f;
    d[2] = 1.0f;
    n[0] = e[1] * g[2] - e[2] * g[1];
    n[1] = e[2] * g[0] - e[0] * g[2];
    n[2] = e[0] * g[1] - e[1] * g[0];
    den = n[0] * d[0] + n[1] * d[1] + n[2] * d[2];
    if (fabsf(den) < 1e-6f) {
        return 0;
    }
    t = (n[0] * o[0] + n[1] * o[1] + n[2] * o[2]) / den;
    if (t < 0.5f) {
        return 0;
    }
    for (i = 0; i < 3; i++) {
        h[i] = d[i] * t - o[i];
    }
    ee = e[0] * e[0] + e[1] * e[1] + e[2] * e[2];
    gg = g[0] * g[0] + g[1] * g[1] + g[2] * g[2];
    eg = e[0] * g[0] + e[1] * g[1] + e[2] * g[2];
    he = h[0] * e[0] + h[1] * e[1] + h[2] * e[2];
    hg = h[0] * g[0] + h[1] * g[1] + h[2] * g[2];
    den = ee * gg - eg * eg;
    u = (he * gg - hg * eg) / den;
    v = (hg * ee - he * eg) / den;
    return u >= 0.0f && u <= 1.0f && v >= 0.0f && v <= 1.0f;
}

/* Random parallelograms around the camera, many crossing the near plane or
 * the guard band: the screen quads must cover exactly the pixels whose ray
 * hits the original, apart from a 2 px rim. */
VRX_TEST(quads_clipping_matches_ray_casting)
{
    static vrx_quad storage[16];
    int i, k, clipped = 0, wrong = 0, range = 0, samples = 0, hits = 0;

    g_seed = 424242u;
    for (i = 0; i < 20000; i++) {
        vrx_quad_list list;
        vrx_view_vertex v[4];
        float o[3], e[3], g[3];
        int n, j, x, y;

        v[0].x = rnd_m(-15, 15);
        v[0].y = rnd_m(-8, 8);
        v[0].z = rnd_m(-6, 25);
        v[1].x = v[0].x + rnd_m(-15, 15);
        v[1].y = v[0].y + rnd_m(-5, 5);
        v[1].z = v[0].z + rnd_m(-15, 15);
        v[3].x = v[0].x + rnd_m(-15, 15);
        v[3].y = v[0].y + rnd_m(-5, 5);
        v[3].z = v[0].z + rnd_m(-15, 15);
        v[2].x = v[1].x + v[3].x - v[0].x;
        v[2].y = v[1].y + v[3].y - v[0].y;
        v[2].z = v[1].z + v[3].z - v[0].z;
        for (k = 0; k < 4; k++) {
            vrx_view_project(&v[k]);
        }
        vrx_quad_list_init(&list, storage, 16);
        n = vrx_quad_add(&list, &v[0], &v[1], &v[2], &v[3], VRX_COLOR_CAR);
        VRX_CHECK(n == list.count && list.dropped == 0, "count");
        clipped += ((v[0].code | v[1].code | v[2].code | v[3].code) &
                    VRX_CODE_CLIP) != 0;
        for (j = 0; j < n; j++) {
            for (k = 0; k < 4; k++) {
                range += storage[j].v[k][0] < -500 ||
                         storage[j].v[k][0] > 820 ||
                         storage[j].v[k][1] < -548 ||
                         storage[j].v[k][1] > 772;
            }
        }
        o[0] = fx32_to_float(v[0].x);
        o[1] = fx32_to_float(v[0].y);
        o[2] = fx32_to_float(v[0].z);
        e[0] = fx32_to_float(v[1].x) - o[0];
        e[1] = fx32_to_float(v[1].y) - o[1];
        e[2] = fx32_to_float(v[1].z) - o[2];
        g[0] = fx32_to_float(v[3].x) - o[0];
        g[1] = fx32_to_float(v[3].y) - o[1];
        g[2] = fx32_to_float(v[3].z) - o[2];
        for (y = 7; y < 224; y += 35) {
            for (x = 5; x < 320; x += 31) {
                int hit = ray_hits(o, e, g, (float)x, (float)y);
                int dx, dy, rim = 0, drawn = 0;
                for (dy = -2; dy <= 2; dy += 2) {
                    for (dx = -2; dx <= 2; dx += 2) {
                        rim |= ray_hits(o, e, g, (float)(x + dx),
                                        (float)(y + dy)) != hit;
                    }
                }
                if (rim) {
                    continue;
                }
                for (j = 0; j < n; j++) {
                    drawn |= covers(&storage[j], (float)x, (float)y);
                }
                samples++;
                hits += hit;
                wrong += drawn != hit;
            }
        }
    }
    printf("    %d of 20000 quads clipped, %d samples (%d covered), %d "
           "wrong\n", clipped, samples, hits, wrong);
    VRX_CHECK(clipped > 5000 && hits > 50000, "the cases are exercised");
    VRX_CHECK(range == 0, "all corners inside the VDP1 range");
    /* Slivers thinner than the sampling rim may differ. */
    VRX_CHECK(wrong * 10000 < samples, "coverage matches ray casting");
}

VRX_TEST(quads_list_is_bounded)
{
    vrx_quad storage[3];
    vrx_quad_list list;
    vrx_view_vertex v[4];
    static const int corner[4][2] = { {-1, -1}, {1, -1}, {1, 1}, {-1, 1} };
    int i;

    for (i = 0; i < 4; i++) {
        v[i].x = corner[i][0] * VRX_ONE;
        v[i].y = corner[i][1] * VRX_ONE;
        v[i].z = 8 * VRX_ONE;
        vrx_view_project(&v[i]);
    }
    memset(storage, 0x55, sizeof storage);
    vrx_quad_list_init(&list, storage, 2);
    for (i = 0; i < 5; i++) {
        vrx_quad_add(&list, &v[0], &v[1], &v[2], &v[3], VRX_COLOR_LEAF);
    }
    VRX_CHECK(list.count == 2 && list.dropped == 3, "full list drops");
    VRX_CHECK(storage[2].color == 0x5555, "nothing written past the end");
    VRX_CHECK(storage[0].v[0][0] == 140 && storage[0].v[0][1] == 132 &&
              storage[0].v[2][0] == 180 && storage[0].v[2][1] == 92,
              "2 m square at 8 m is 40 px, up is up, right is right");
    VRX_CHECK(storage[0].color == VRX_COLOR_LEAF, "colour kept");

    for (i = 0; i < 4; i++) {
        v[i].x += 20 * VRX_ONE;
        vrx_view_project(&v[i]);
    }
    vrx_quad_list_init(&list, storage, 2);
    VRX_CHECK(vrx_quad_add(&list, &v[0], &v[1], &v[2], &v[3],
                           VRX_COLOR_LEAF) == 0 && list.count == 0,
              "off-screen quad is skipped");
}

/* A driven lap: every sampled pixel whose ray meets the ground on the road
 * must be covered by a road quad, and no other pixel may be. */
VRX_TEST(quads_road_matches_the_track)
{
    static vrx_quad storage[700];
    vrx_sim_state sim;
    vrx_sim_input in;
    vrx_chase_camera_fx cam;
    vrx_render_scene scene;
    int t, i, k, most = 0, range = 0, dropped = 0;
    int samples = 0, on_road = 0, wrong = 0;

    vrx_track_init(vrx_track_circuit_v1, VRX_TRACK_CIRCUIT_V1_COUNT);
    VRX_CHECK(vrx_road_quads_init() == 1, "road edges built");
    vrx_sim_reset(&sim);
    vrx_chase_camera_fx_reset(&cam);
    memset(&scene, 0, sizeof scene);
    for (t = 0; t < 2800; t++) {
        vrx_quad_list list;
        vrx_view view;
        fview fv;
        int x, y;

        vrx_determinism_drive(&sim, &in);
        vrx_sim_step(&sim, &in);
        vrx_chase_camera_fx_update(&cam, &sim, &scene);
        vrx_view_set(&view, &scene);
        vrx_quad_list_init(&list, storage, 700);
        vrx_road_quads_add(&list, &view, sim.track_hint);
        most = list.count > most ? list.count : most;
        dropped += list.dropped;
        for (i = 0; i < list.count; i++) {
            for (k = 0; k < 4; k++) {
                range += storage[i].v[k][0] < -500 ||
                         storage[i].v[k][0] > 820 ||
                         storage[i].v[k][1] < -548 ||
                         storage[i].v[k][1] > 772;
            }
        }
        if (t % 20 != 0) {
            continue;
        }
        fview_set(&fv, &scene);
        for (y = 2; y < 224; y += 4) {
            for (x = 3; x < 320; x += 7) {
                float dx = ((float)x - 160.0f) / 160.0f;
                float dy = (112.0f - (float)y) / 160.0f;
                float ahead = fv.cp - dy * fv.sp;
                float down = -(dy * fv.cp + fv.sp);
                float reach, lat, rim;
                fx32 p[3];
                vrx_track_hit hit;
                int want, drawn = 0;

                if (down < 0.01f) {
                    continue; /* sky */
                }
                reach = fv.pos[1] / down;
                p[0] = fx32_from_float(
                    fv.pos[0] + reach * (ahead * fv.sy + dx * fv.cy));
                p[1] = 0;
                p[2] = fx32_from_float(
                    fv.pos[2] + reach * (ahead * fv.cy - dx * fv.sy));
                if (reach > 150.0f || !vrx_track_detect(p, -1, &hit)) {
                    continue;
                }
                lat = fabsf(fx32_to_float(hit.lateral_offset));
                want = lat < 6.0f;
                /* One pixel on the ground here, plus the bend of the
                 * segments the nearest-segment test does not see. */
                rim = 0.35f + 1.5f * reach * reach / (160.0f * fv.pos[1]);
                if (fabsf(lat - 6.0f) < rim) {
                    continue;
                }
                for (i = 0; i < list.count; i++) {
                    drawn |= covers(&storage[i], (float)x, (float)y);
                }
                samples++;
                on_road += want;
                wrong += drawn != want;
            }
        }
    }
    printf("    up to %d road quads; %d samples, %d on the road, %d wrong\n",
           most, samples, on_road, wrong);
    VRX_CHECK(dropped == 0 && most < 250, "the list is small enough");
    VRX_CHECK(range == 0, "all corners inside the VDP1 range");
    VRX_CHECK(on_road > 10000 && samples - on_road > 10000, "both kinds");
    VRX_CHECK(wrong == 0, "the drawn road is the driven road");
}

const vrx_test_case vrx_quads_tests[] = {
    { "quads: camera matches the float camera", quads_camera_matches_float },
    { "quads: projection matches float", quads_projection_matches_float },
    { "quads: horizon matches float", quads_horizon_matches_float },
    { "quads: clipping matches ray casting",
      quads_clipping_matches_ray_casting },
    { "quads: road matches the track", quads_road_matches_the_track },
    { "quads: list is bounded", quads_list_is_bounded },
};
const int vrx_quads_count = (int)(sizeof(vrx_quads_tests) /
                                  sizeof(vrx_quads_tests[0]));
