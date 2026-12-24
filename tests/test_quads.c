/* Suite 17: fixed-point camera, projection and quad list (S4-4), against the
 * float camera and float geometry. */

#include "test_harness.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "ai/vrx_race.h"
#include "core/vrx_determinism.h"
#include "graphics/vrx_camera.h"
#include "graphics/vrx_camera_fx.h"
#include "graphics/vrx_camera_mode.h"
#include "graphics/vrx_camera_top.h"
#include "graphics/vrx_camera_top_fx.h"
#include "graphics/vrx_overview_camera.h"
#include "graphics/vrx_overview_fx.h"
#include "graphics/vrx_car_models.h"
#include "graphics/vrx_object_quads.h"
#include "graphics/vrx_quads.h"
#include "graphics/vrx_render.h"
#include "graphics/vrx_road_marks.h"
#include "graphics/vrx_road_quads.h"
#include "math/fx_trig.h"
#include "physics/vrx_physics.h"
#include "world/track_circuit_v1.h"
#include "world/vrx_circuits.h"
#include "world/vrx_raised.h"
#include "world/vrx_scenery.h"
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

/* The high-res screen (D-OPT-2): the same view, twice as fine, and never a
 * corner outside what VDP1 takes. */
VRX_TEST(quads_double_resolution)
{
    vrx_quad storage[16];
    vrx_quad_list list;
    int i, k, j, off = 0, range = 0, added = 0;

    g_seed = 77u;
    for (i = 0; i < 20000; i++) {
        vrx_view_vertex a, b, v[4];

        a.x = rnd_m(-20, 20);
        a.y = rnd_m(-20, 20);
        a.z = rnd_m(1, 60);
        b = a;
        vrx_view_project(&a);
        vrx_quads_set_double(1);
        vrx_view_project(&b);
        if (!(a.code & VRX_CODE_CLIP) && !(b.code & VRX_CODE_CLIP)) {
            off += abs(b.sx - 2 * a.sx) > 2 || abs(b.sy - 2 * a.sy) > 2;
        }
        for (k = 0; k < 4; k++) {
            v[k].x = rnd_m(-20, 20);
            v[k].y = rnd_m(-20, 20);
            v[k].z = rnd_m(-5, 40);
            vrx_view_project(&v[k]);
        }
        vrx_quad_list_init(&list, storage, 16);
        added += vrx_quad_add(&list, &v[0], &v[1], &v[2], &v[3],
                              VRX_COLOR_LEAF);
        for (j = 0; j < list.count; j++) {
            for (k = 0; k < 4; k++) {
                range += storage[j].v[k][0] < -1024 ||
                         storage[j].v[k][0] > 1023 ||
                         storage[j].v[k][1] < -1024 ||
                         storage[j].v[k][1] > 1023;
            }
        }
        vrx_quads_set_double(0);
    }
    VRX_CHECK(added > 5000, "the cases are exercised");
    VRX_CHECK(off == 0, "the same places at twice the size");
    VRX_CHECK(range == 0, "all corners inside the VDP1 range");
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

/* Look through sample pixels at the ground: road drawn exactly where the
 * track is? Adds to n: samples, samples on the road, wrong ones. */
static void road_samples(const vrx_quad_list *list,
                         const vrx_render_scene *scene, int n[3])
{
    fview fv;
    int i, x, y;

    fview_set(&fv, scene);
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
            for (i = 0; i < list->count; i++) {
                drawn |= covers(&list->quads[i], (float)x, (float)y);
            }
            n[0]++;
            n[1] += want;
            n[2] += drawn != want;
        }
    }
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
    int n[3] = { 0, 0, 0 };

    vrx_track_init(vrx_track_circuit_v1, VRX_TRACK_CIRCUIT_V1_COUNT);
    VRX_CHECK(vrx_road_quads_init() == 1, "road edges built");
    vrx_sim_reset(&sim);
    vrx_chase_camera_fx_reset(&cam);
    memset(&scene, 0, sizeof scene);
    for (t = 0; t < 2800; t++) {
        vrx_quad_list list;
        vrx_view view;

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
        road_samples(&list, &scene, n);
    }
    printf("    up to %d road quads; %d samples, %d on the road, %d wrong\n",
           most, n[0], n[1], n[2]);
    VRX_CHECK(dropped == 0 && most < 250, "the list is small enough");
    VRX_CHECK(range == 0, "all corners inside the VDP1 range");
    VRX_CHECK(n[1] > 10000 && n[0] - n[1] > 10000, "both kinds");
    VRX_CHECK(n[2] == 0, "the drawn road is the driven road");
}

/* ---- Whole picture against the PC renderer --------------------------- */

static uint8_t g_pc[VRX_RENDER_WIDTH * VRX_RENDER_HEIGHT *
                    VRX_RENDER_BYTES_PER_PIXEL];
static uint16_t g_pic[VRX_QUADS_HEIGHT][VRX_QUADS_WIDTH]; /* color_of */

/* The colour word of an RGB value: every palette colour, and the shades of
 * the large scenery (D-SCN-1). -1 = none of them. */
static int color_of(const uint8_t rgb[3])
{
    static int16_t slot[4096]; /* word + 1, by a hash of its RGB */
    static int filled;
    uint8_t c[3];
    unsigned at;
    int pass, base, level, word;

    /* The first pass fills the table, once. */
    for (pass = filled; pass < 1; pass++) {
        for (level = 0; level < VRX_SHADE_LEVELS; level++) {
            for (base = level ? VRX_COLOR_AUTUMN : 0; base < VRX_COLOR_COUNT;
                 base++) {
                word = VRX_COLOR_WORD(base, level);
                vrx_color_word_rgb((uint16_t)word, c);
                at = (c[0] * 961u + c[1] * 31u + c[2]) & 4095u;
                while (slot[at] != 0) {
                    uint8_t other[3];

                    vrx_color_word_rgb((uint16_t)(slot[at] - 1), other);
                    if (memcmp(other, c, 3) == 0) {
                        break; /* the same colour under another name */
                    }
                    at = (at + 1) & 4095u;
                }
                slot[at] = slot[at] != 0 ? slot[at] : (int16_t)(word + 1);
            }
        }
        filled = 1;
    }
    at = (rgb[0] * 961u + rgb[1] * 31u + rgb[2]) & 4095u;
    for (; slot[at] != 0; at = (at + 1) & 4095u) {
        vrx_color_word_rgb((uint16_t)(slot[at] - 1), c);
        if (memcmp(rgb, c, 3) == 0) {
            return slot[at] - 1;
        }
    }
    return -1;
}

static int pc_color(int x, int y)
{
    return color_of(&g_pc[(y * VRX_RENDER_WIDTH + x) * 3]);
}

/* The PC picture is twice the size and 16 rows taller at each end. Returns
 * -1 within 2 pixels of an edge between colours. */
static int pc_color_safe(int x, int y)
{
    int c = pc_color(2 * x, 2 * y + 16), dx, dy;
    for (dy = -4; dy <= 4; dy += 2) {
        for (dx = -4; dx <= 4; dx += 2) {
            int px = 2 * x + dx, py = 2 * y + 16 + dy;
            if (px >= 0 && px < VRX_RENDER_WIDTH && pc_color(px, py) != c) {
                return -1;
            }
        }
    }
    return c;
}

/* Paint the list in order, like VDP1. */
static void paint(const vrx_quad_list *list)
{
    int i, k, x, y;

    for (y = 0; y < VRX_QUADS_HEIGHT; y++) {
        for (x = 0; x < VRX_QUADS_WIDTH; x++) {
            g_pic[y][x] = VRX_COLOR_SKY;
        }
    }
    for (i = 0; i < list->count; i++) {
        const vrx_quad *q = &list->quads[i];
        int x0 = 9999, x1 = -9999, y0 = 9999, y1 = -9999, word;
        uint8_t rgb[3];

        vrx_color_word_rgb(q->color, rgb);
        word = color_of(rgb);
        word = word < 0 ? (int)VRX_COLOR_BASE(q->color) : word; /* cars */
        for (k = 0; k < 4; k++) {
            x0 = q->v[k][0] < x0 ? q->v[k][0] : x0;
            x1 = q->v[k][0] > x1 ? q->v[k][0] : x1;
            y0 = q->v[k][1] < y0 ? q->v[k][1] : y0;
            y1 = q->v[k][1] > y1 ? q->v[k][1] : y1;
        }
        for (y = y0 < 0 ? 0 : y0; y <= y1 && y < VRX_QUADS_HEIGHT; y++) {
            for (x = x0 < 0 ? 0 : x0; x <= x1 && x < VRX_QUADS_WIDTH; x++) {
                if (covers(q, (float)x, (float)y)) {
                    g_pic[y][x] = (uint16_t)word;
                }
            }
        }
    }
}

static int is_barrier(int c)
{
    return c == VRX_COLOR_BARRIER_RED || c == VRX_COLOR_BARRIER_WHITE;
}

/* The PC barrier goes 0.25 m into the ground (0.8 m above it), seen here
 * because there is no ground. Is this pixel just below a drawn one, no
 * further than that part reaches? */
static int barrier_foot(int x, int y)
{
    int gap = 0, high = 0;
    while (y - gap >= 0 && !is_barrier(g_pic[y - gap][x])) {
        gap++;
    }
    while (y - gap - high >= 0 && is_barrier(g_pic[y - gap - high][x])) {
        high++;
    }
    return high > 0 && gap <= 2 + high * 2 / 5;
}

/* Cameras all around the car, at places all around the circuit, the car at
 * odd angles and up against the barrier. Away from edges every pixel must have
 * the colour the PC's depth buffer gives it. The PC raises the road, and
 * its library spoils large ground and road triangles at such angles, so that
 * comparison has neither; the road is checked against the track instead. The
 * few wrong pixels allowed: some cars here stick through the
 * barrier, which no drawing order can show. */
VRX_TEST(quads_picture_matches_the_pc_renderer)
{
    static vrx_quad storage[700];
    static int pair[VRX_COLOR_COUNT][VRX_COLOR_COUNT];
    const vrx_scenery *scn;
    const vrx_track_segment *segs;
    int place, angle, x, y, a, b, most = 0, range = 0;
    int samples = 0, wrong = 0, worst = 0, most_road = 0;
    int road[3] = { 0, 0, 0 }, pictures = 0, not_car = 0;

    vrx_track_init(vrx_track_circuit_v1, VRX_TRACK_CIRCUIT_V1_COUNT);
    vrx_scenery_init();
    vrx_road_quads_init();
    vrx_render_init(NULL);
    segs = vrx_track_segments();
    scn = vrx_scenery_get();
    memset(pair, 0, sizeof pair);
    for (place = 0; place < 16; place++) {
        for (angle = 0; angle < 12; angle++) {
            const vrx_track_segment *s = &segs[place * 16 + 3];
            fx_turn heading = fx_atan2(s->tangent[0], s->tangent[2]);
            fx_turn cam_yaw = (fx_turn)(heading + angle * 5461 + place * 300);
            /* Centre, right and left; the last two near the barrier (12 m:
             * the car models of 2026-12-20 are longer than the old box
             * and stuck through it at 13 m, which no order can draw). */
            fx32 off = place % 3 == 0 ? 0 : place % 3 == 1 ? 12 : -12;
            vrx_render_scene scene;
            vrx_car_spin spin;
            vrx_quad_list list;
            vrx_view view;
            int i, k, bad = 0, near_tree = 0;

            memset(&scene, 0, sizeof scene);
            memset(&spin, 0, sizeof spin);
            scene.car_position[0] = s->center[0] + s->tangent[2] * off;
            scene.car_position[1] = VRX_PHYS_CG_HEIGHT;
            scene.car_position[2] = s->center[2] - s->tangent[0] * off;
            scene.car_yaw = (fx_turn)(heading + place * 4000);
            scene.car_pitch = (fx_turn)(place % 5 * 150 - 300);
            scene.car_roll = (fx_turn)(place % 4 * 200 - 300);
            scene.car_steer = place % 2 ? 2048 : -2048;
            for (i = 0; i < 4; i++) {
                scene.wheel_suspension[i] = 16384;
            }
            scene.draw_scenery = 1;
            scene.camera_look_at = 1;
            for (i = 0; i < 3; i++) {
                scene.camera_target[i] = scene.car_position[i];
                scene.camera_position[i] = scene.car_position[i];
            }
            scene.camera_target[1] += VRX_HALF;
            scene.camera_position[0] -= fx_sin(cam_yaw) * 15 / 2;
            scene.camera_position[1] += fx32_from_float(2.8f);
            scene.camera_position[2] -= fx_cos(cam_yaw) * 15 / 2;

            for (i = 0; i < scn->tree_count; i++) {
                near_tree |=
                    abs(scn->tree[i].x - scene.camera_position[0]) +
                        abs(scn->tree[i].z - scene.camera_position[2]) <
                    4 * VRX_ONE;
            }
            if (near_tree) {
                continue; /* inside the leaves: nothing sensible to see */
            }
            pictures++;
            vrx_render_frame(&scene, g_pc, NULL);
            vrx_view_set(&view, &scene);
            vrx_quad_list_init(&list, storage, 700);
            vrx_road_quads_add(&list, &view, place * 16 + 3);
            road_samples(&list, &scene, road);
            most_road = list.count > most_road ? list.count : most_road;
            vrx_quad_list_init(&list, storage, 700);
            vrx_object_quads_add(&list, &view, &scene, &spin,
                                 place * 16 + 3);
            most = list.count > most ? list.count : most;
            VRX_CHECK(list.dropped == 0, "list large enough");
            for (i = 0; i < list.count; i++) {
                for (k = 0; k < 4; k++) {
                    range += storage[i].v[k][0] < -500 ||
                             storage[i].v[k][0] > 820 ||
                             storage[i].v[k][1] < -548 ||
                             storage[i].v[k][1] > 772;
                }
            }
            paint(&list);
            for (y = 0; y < VRX_QUADS_HEIGHT; y++) {
                for (x = 0; x < VRX_QUADS_WIDTH; x++) {
                    int want = pc_color_safe(x, y);
                    if (is_barrier(want) && g_pic[y][x] == VRX_COLOR_SKY &&
                        barrier_foot(x, y)) {
                        continue;
                    }
                    if (want >= 0) {
                        samples++;
                        if (g_pic[y][x] != want) {
                            bad++;
                            not_car += want != VRX_COLOR_CAR &&
                                       want != VRX_COLOR_GLASS &&
                                       want != VRX_COLOR_TRIM &&
                                       want != VRX_COLOR_TAIL_LIGHT &&
                                       want != VRX_COLOR_HEAD_LIGHT;
                            pair[want][g_pic[y][x]]++;
                        }
                    }
                }
            }
            wrong += bad;
            worst = bad > worst ? bad : worst;
            if (bad > 250) {
                printf("    place %d angle %d: %d wrong\n", place, angle,
                       bad);
            }
        }
    }
    for (a = 0; a < VRX_COLOR_COUNT; a++) {
        for (b = 0; b < VRX_COLOR_COUNT; b++) {
            if (pair[a][b] > 50) {
                printf("    PC colour %d drawn as %d: %d\n", a, b,
                       pair[a][b]);
            }
        }
    }
    printf("    up to %d road quads; %d of %d road samples wrong\n", most_road,
           road[2], road[0]);
    printf("    %d pictures, up to %d quads; %d of %d pixels wrong, worst "
           "picture %d\n",
           pictures, most, wrong, samples, worst);
    VRX_CHECK(range == 0, "all corners inside the VDP1 range");
    VRX_CHECK(road[2] * 10000 < road[0], "road where the track is");
    VRX_CHECK(not_car * 20000 < samples, "scenery as on the PC");
    VRX_CHECK(wrong * 2000 < samples && worst < 250, "car as on the PC");
}

/* ---- Car models (owner task 2026-12-20) ----------------------------- */

/* The drawing order of vrx_car_quads_add holds only if every part is
 * convex and the planes between the parts really separate them. */
VRX_TEST(cars_models_are_convex_and_split)
{
    const fx32 mm = 66; /* 1 mm */
    int id, i, j, k;

    for (id = 0; id < VRX_CAR_SALOON_COUNT; id++) {
        const vrx_car_model *m = vrx_car_model_get(id);
        const vrx_car_part *up = &m->part[VRX_CAR_PART_UPPER];
        fx32 deck_front = -100 * VRX_ONE, deck_rear = 100 * VRX_ONE;
        fx32 upper_hw = 0;

        int body_parts = m->mirror_part ? m->mirror_part : m->part_count;

        VRX_CHECK(body_parts == 3 || body_parts == 4, "3 or 4 parts");
        VRX_CHECK(m->mirror_part == 0 || m->part_count == body_parts + 2,
                  "two door mirrors after them");
        for (i = 0; i < up->vert_count; i++) {
            const fx_vec3 *v = &up->vert[i];

            if (v->y == m->belt_y) {
                deck_front = v->z > deck_front ? v->z : deck_front;
                deck_rear = v->z < deck_rear ? v->z : deck_rear;
            }
            upper_hw = abs(v->x) > upper_hw ? abs(v->x) : upper_hw;
        }
        /* The wheels stand 5 cm out of the body sides (D-CAR-8). */
        VRX_CHECK(upper_hw >= VRX_CAR_LOWER_HALF_WIDTH,
                  "upper body as wide as the lower body");

        for (i = 0; i < m->part_count; i++) {
            const vrx_car_part *p = &m->part[i];

            for (j = 0; j < p->face_count; j++) {
                const vrx_car_face *f = &p->face[j];
                fx32 len = fx_vec3_dot(f->n, f->n);

                VRX_CHECK(len > VRX_ONE - 200 && len < VRX_ONE + 200,
                          "unit normal");
                for (k = 0; k < p->vert_count; k++) {
                    VRX_CHECK(fx_vec3_dot(f->n, p->vert[k]) <= f->d + mm,
                              "part convex, normal outward");
                }
            }
            for (k = 0; k < p->vert_count; k++) {
                const fx_vec3 *v = &p->vert[k];

                if (i == VRX_CAR_PART_LOWER) {
                    VRX_CHECK(v->y <= m->fender_y &&
                                  abs(v->x) <= VRX_CAR_LOWER_HALF_WIDTH,
                              "lower body below the fenders, within its sides");
                } else if (i == VRX_CAR_PART_UPPER) {
                    VRX_CHECK(v->y >= m->fender_y && v->y <= m->belt_y,
                              "upper body between fenders and belt");
                } else {
                    VRX_CHECK(v->y >= m->belt_y, "top part above the belt");
                    VRX_CHECK(v->y > m->belt_y ||
                                  (abs(v->x) <= upper_hw &&
                                   v->z <= deck_front && v->z >= deck_rear),
                              "top part stands on the deck");
                    if (m->mirror_part != 0) { /* D-CAR-9 */
                        VRX_CHECK(i < body_parts
                                      ? abs(v->x) < VRX_CAR_MIRROR_PLANE
                                  : i == body_parts
                                      ? v->x < -VRX_CAR_MIRROR_PLANE
                                      : v->x > VRX_CAR_MIRROR_PLANE,
                                  "cabin and mirrors split by x");
                    }
                    if (body_parts == 4 && i < body_parts) {
                        VRX_CHECK(i == VRX_CAR_PART_TOP
                                      ? v->z < m->top_split_z
                                      : v->z > m->top_split_z,
                                  "top parts split by z");
                    }
                }
            }
        }
        for (i = 0; i < m->decal_count; i++) {
            const vrx_car_decal *d = &m->decal[i];
            const vrx_car_face *f = &m->part[d->part].face[d->face];

            for (k = 0; k < 4; k++) {
                fx32 out = fx_vec3_dot(f->n, d->p[k]) - f->d;

                VRX_CHECK(out > fx32_from_float(0.019f) &&
                              out < fx32_from_float(0.021f),
                          "decal 2 cm out of its face");
            }
        }
    }
    /* Wheel tops at the static suspension length stay under the fenders. */
    {
        fx_vec3 mount;

        vrx_phys_wheel_mount_body(0, &mount);
        for (id = 0; id < VRX_CAR_SALOON_COUNT; id++) {
            VRX_CHECK(mount.y - (16384 - 19661) + 19661 <=
                          vrx_car_model_get(id)->fender_y,
                      "wheel top below the fender line");
        }
    }
    VRX_CHECK(vrx_shade_level(VRX_ONE) == 0, "lit face: level 0");
    VRX_CHECK(vrx_shade_level(0) == VRX_SHADE_LEVELS - 1 &&
                  vrx_shade_level(-VRX_ONE) == VRX_SHADE_LEVELS - 1,
              "faces away: darkest level");
    for (i = 1; i <= 16; i++) {
        VRX_CHECK(vrx_shade_level(VRX_ONE * i / 16) <=
                      vrx_shade_level(VRX_ONE * (i - 1) / 16),
                  "more light, lighter");
    }
}

/* Quads of one car all around it, the chase camera's height and distance:
 * about what the old box car took (24-25), so the S4-8 frame budget holds.
 * The finer meshes (D-CAR-9/10) take about 25 more.
 * Flat shading only sets the level bits. */
VRX_TEST(cars_quads_within_budget)
{
    static vrx_quad storage[200];
    int id, angle;

    for (id = 0; id < VRX_CAR_SALOON_COUNT; id++) {
        int most = 0, behind = 0;

        for (angle = 0; angle < 12; angle++) {
            fx_turn a = (fx_turn)(angle * 5461);
            vrx_render_scene scene;
            vrx_car_spin spin;
            vrx_quad_list list;
            vrx_view view;
            int i, shade, levels = 0, plain = 0;

            for (shade = 0; shade < 2; shade++) {
                memset(&scene, 0, sizeof scene);
                memset(&spin, 0, sizeof spin);
                scene.car_model = id;
                scene.flat_shading = shade;
                scene.car_position[1] = VRX_PHYS_CG_HEIGHT;
                for (i = 0; i < 4; i++) {
                    scene.wheel_suspension[i] = 16384;
                }
                scene.camera_look_at = 1;
                scene.camera_target[1] = VRX_HALF;
                scene.camera_position[0] = -fx_sin(a) * 15 / 2;
                scene.camera_position[1] = fx32_from_float(2.8f);
                scene.camera_position[2] = -fx_cos(a) * 15 / 2;
                vrx_view_set(&view, &scene);
                vrx_quad_list_init(&list, storage, 200);
                vrx_car_quads_add(&list, &view, &scene, &spin);
                for (i = 0; i < list.count; i++) {
                    if (shade) {
                        levels |= 1 << VRX_COLOR_LEVEL(storage[i].color);
                    } else {
                        plain += VRX_COLOR_LEVEL(storage[i].color) == 0;
                    }
                }
                if (!shade) {
                    VRX_CHECK(plain == list.count, "no shading: palette");
                }
            }
            VRX_CHECK((levels & (levels - 1)) != 0, "shading: several levels");
            most = list.count > most ? list.count : most;
            behind = angle == 0 && list.count > behind ? list.count : behind;
        }
        printf("    car %d quads: up to %d all round, %d from behind\n", id,
               most, behind);
        VRX_CHECK(behind <= 49, "chase view: within budget");
        VRX_CHECK(most <= 61, "any view: within budget");
    }
}


/* Brake lights (D-BRK-1): the tail lights of every car that show (two,
 * and those round the corners of a saloon) change to the
 * bright colour, unshaded, and nothing else changes: same quads, same
 * number. */
VRX_TEST(car_brake_lights)
{
    static vrx_quad off[200], on[200];
    int id;

    for (id = 0; id < VRX_CAR_MODEL_COUNT; id++) {
        vrx_render_scene scene;
        vrx_car_spin spin;
        vrx_quad_list a, b;
        vrx_view view;
        int i, lit = 0, other = 0;

        memset(&scene, 0, sizeof scene);
        memset(&spin, 0, sizeof spin);
        scene.car_model = id;
        scene.flat_shading = 1;
        scene.car_position[1] = vrx_car_model_get(id)->cg_height;
        for (i = 0; i < 4; i++) {
            scene.wheel_suspension[i] = 32768;
        }
        scene.camera_look_at = 1;
        scene.camera_target[1] = VRX_HALF;
        scene.camera_position[1] = fx32_from_int(2);
        scene.camera_position[2] = fx32_from_int(-6);
        vrx_view_set(&view, &scene);
        vrx_quad_list_init(&a, off, 200);
        vrx_car_quads_add(&a, &view, &scene, &spin);
        scene.car_braking = 1;
        vrx_quad_list_init(&b, on, 200);
        vrx_car_quads_add(&b, &view, &scene, &spin);
        VRX_CHECK(a.count == b.count, "brake lights add no quads");
        for (i = 0; i < a.count && i < b.count; i++) {
            if (on[i].color == VRX_COLOR_BRAKE_LIGHT) {
                lit += VRX_COLOR_BASE(off[i].color) == VRX_COLOR_TAIL_LIGHT;
            } else {
                other += on[i].color != off[i].color;
            }
        }
        VRX_CHECK(lit >= 2 && other == 0, "the tail lights lit, the rest as is");
    }
}

/* ---- Dune buggy (buggy-4, D-BUG-20/21) ------------------------------ */

/* The buggy at the origin, yaw 0, at its own static ride height. */
static void buggy_scene(vrx_render_scene *scene, int shade)
{
    int w;

    memset(scene, 0, sizeof *scene);
    scene->car_model = VRX_CAR_BUGGY;
    scene->flat_shading = shade;
    scene->car_position[1] = vrx_car_model_get(VRX_CAR_BUGGY)->cg_height;
    for (w = 0; w < 4; w++) {
        vrx_car_wheel_geom g;

        vrx_car_model_wheel(VRX_CAR_BUGGY, w, &g);
        scene->wheel_suspension[w] = g.sus_static;
    }
    scene->camera_look_at = 1;
}

static int buggy_quads(const vrx_render_scene *scene, vrx_quad *storage,
                       int capacity)
{
    vrx_car_spin spin;
    vrx_quad_list list;
    vrx_view view;

    memset(&spin, 0, sizeof spin);
    vrx_view_set(&view, scene);
    vrx_quad_list_init(&list, storage, (uint16_t)capacity);
    vrx_car_quads_add(&list, &view, scene, &spin);
    return list.count;
}

/* The order of the buggy layout holds only if its parts are convex and the
 * planes of vrx_car_models.h separate them, the wheels included. */
VRX_TEST(buggy_model_is_convex_and_split)
{
    const fx32 mm = 66; /* 1 mm */
    const vrx_car_model *m = vrx_car_model_get(VRX_CAR_BUGGY);
    int i, j, k, w, id;

    VRX_CHECK(strcmp(vrx_car_model_name(VRX_CAR_BUGGY), "Buggy") == 0,
              "named Buggy");
    VRX_CHECK(m->layout == VRX_CAR_LAYOUT_BUGGY &&
                  m->part_count == VRX_CAR_BUGGY_FENDER + 4,
              "buggy layout, seven parts");
    for (i = 0; i < m->part_count; i++) {
        const vrx_car_part *p = &m->part[i];

        for (j = 0; j < p->face_count; j++) {
            const vrx_car_face *f = &p->face[j];
            fx32 len = fx_vec3_dot(f->n, f->n);

            VRX_CHECK(len > VRX_ONE - 200 && len < VRX_ONE + 200,
                      "unit normal");
            for (k = 0; k < p->vert_count; k++) {
                VRX_CHECK(fx_vec3_dot(f->n, p->vert[k]) <= f->d + mm,
                          "part convex, normal outward");
            }
        }
        for (k = 0; k < p->vert_count; k++) {
            const fx_vec3 *v = &p->vert[k];

            if (i == VRX_CAR_BUGGY_BUMPER) {
                VRX_CHECK(v->z > m->bumper_z, "bumper ahead of its plane");
                continue;
            }
            VRX_CHECK(v->z < m->bumper_z, "the rest behind the bumper");
            if (i == VRX_CAR_BUGGY_TUB || i == VRX_CAR_BUGGY_TOP) {
                VRX_CHECK(abs(v->x) <= m->side_x,
                          "tub and top within the tub's sides");
                VRX_CHECK(i == VRX_CAR_BUGGY_TUB ? v->y <= m->belt_y
                                                 : v->y >= m->belt_y,
                          "tub below the belt, top above it");
            } else {
                int corner = i - VRX_CAR_BUGGY_FENDER;

                VRX_CHECK(abs(v->x) >= m->side_x &&
                              (v->x > 0) == ((corner & 1) != 0),
                          "fender outside the tub, on its side");
                VRX_CHECK(corner < 2 ? v->z > m->axle_z : v->z < m->axle_z,
                          "fenders split by axle_z");
                VRX_CHECK(v->y >= p->vert[0].y, "fender bottom at point 0");
            }
        }
    }
    for (w = 0; w < 4; w++) {
        const vrx_car_part *fender = &m->part[VRX_CAR_BUGGY_FENDER + w];
        vrx_car_wheel_geom g;
        fx32 cy, in_x, out_x, f_in = 100 * VRX_ONE, f_out = 0;

        vrx_car_model_wheel(VRX_CAR_BUGGY, w, &g);
        cy = g.mount.y - (g.sus_static - g.radius);
        in_x = abs(g.mount.x) - g.half_width;
        out_x = abs(g.mount.x) + g.half_width;
        for (k = 0; k < fender->vert_count; k++) {
            fx32 x = abs(fender->vert[k].x);

            f_in = x < f_in ? x : f_in;
            f_out = x > f_out ? x : f_out;
        }
        VRX_CHECK((g.mount.x > 0) == ((w & 1) != 0), "wheel on its side");
        VRX_CHECK(in_x >= m->side_x, "wheel outside the tub's sides");
        VRX_CHECK(w < 2 ? g.mount.z - g.radius > m->axle_z
                        : g.mount.z + g.radius < m->axle_z,
                  "wheels split by axle_z");
        VRX_CHECK(g.mount.z + g.radius < m->bumper_z,
                  "wheel behind the bumper");
        VRX_CHECK(cy + g.radius <= fender->vert[0].y,
                  "wheel top under its fender at static ride");
        VRX_CHECK(f_in <= in_x && f_out >= out_x, "fender as wide as the wheel");
        VRX_CHECK(abs(cy - g.radius + m->cg_height) <= 1000,
                  "wheel on the ground at static ride (1.5 cm)");
        VRX_CHECK(g.sus_static >= g.sus_min && g.sus_static <= g.sus_max,
                  "static length within the travel");
    }
    for (i = 0; i < m->decal_count; i++) {
        const vrx_car_decal *d = &m->decal[i];
        const vrx_car_face *f = &m->part[d->part].face[d->face];

        for (k = 0; k < 4; k++) {
            fx32 out = fx_vec3_dot(f->n, d->p[k]) - f->d;

            VRX_CHECK(out > fx32_from_float(0.019f) &&
                          out < fx32_from_float(0.021f),
                      "decal 2 cm out of its face");
        }
    }
    /* The saloons keep the physics car's wheels exactly. */
    for (id = 0; id < VRX_CAR_SALOON_COUNT; id++) {
        VRX_CHECK(vrx_car_model_get(id)->layout == VRX_CAR_LAYOUT_SALOON &&
                      vrx_car_model_get(id)->cg_height == VRX_PHYS_CG_HEIGHT,
                  "saloon layout and ride height");
        for (w = 0; w < 4; w++) {
            vrx_car_wheel_geom g;
            fx_vec3 mount;

            vrx_car_model_wheel(id, w, &g);
            vrx_phys_wheel_mount_body(w, &mount);
            VRX_CHECK(g.mount.x == mount.x && g.mount.y == mount.y &&
                          g.mount.z == mount.z && g.radius == 19660 &&
                          g.half_width == 6553 &&
                          g.sus_min == VRX_PHYS_SUS_MIN &&
                          g.sus_max == VRX_PHYS_SUS_MAX &&
                          g.sus_static == 16384,
                      "saloon wheels as the physics car's");
        }
    }
}

/* Quads of one buggy (D-BUG-21): from the game's chase camera (4.4 m
 * behind, 1.45 m over the CoM, aiming 6 m ahead at 0.9 m), from that
 * camera swung up to 30 degrees round the car (cornering), and all round
 * at the saloon test's 7.5 m and 2.8 m and low at 0.3 m (inner wheel caps
 * under the tub). Six buggies on the Saturn: about 30 or fewer from the
 * chase view. */
VRX_TEST(buggy_quads_within_budget)
{
    static vrx_quad storage[200];
    vrx_render_scene scene;
    fx32 cg = vrx_car_model_get(VRX_CAR_BUGGY)->cg_height;
    int chase = 0, swung = 0, ring = 0, low = 0, angle, i, n, levels = 0;

    for (angle = -6; angle <= 6; angle++) { /* 5 degree steps */
        fx_turn a = (fx_turn)(angle * 910);

        buggy_scene(&scene, 1);
        scene.camera_position[0] = -fx32_mul(fx_sin(a), 288358);
        scene.camera_position[1] = cg + 95027;
        scene.camera_position[2] = -fx32_mul(fx_cos(a), 288358);
        scene.camera_target[0] = fx32_mul(fx_sin(a), 393216);
        scene.camera_target[1] = cg + 58982;
        scene.camera_target[2] = fx32_mul(fx_cos(a), 393216);
        n = buggy_quads(&scene, storage, 200);
        if (angle == 0) {
            chase = n;
            for (i = 0; i < n; i++) {
                levels |= 1 << VRX_COLOR_LEVEL(storage[i].color);
            }
        }
        swung = n > swung ? n : swung;
    }
    for (angle = 0; angle < 24; angle++) { /* 15 degree steps */
        fx_turn a = (fx_turn)(angle * 2731);
        int pass;

        for (pass = 0; pass < 2; pass++) {
            buggy_scene(&scene, 1);
            scene.camera_target[1] = pass ? fx32_from_float(0.3f) : VRX_HALF;
            scene.camera_position[0] = -fx_sin(a) * 15 / 2;
            scene.camera_position[1] =
                fx32_from_float(pass ? 0.3f : 2.8f);
            scene.camera_position[2] = -fx_cos(a) * 15 / 2;
            n = buggy_quads(&scene, storage, 200);
            if (pass) {
                low = n > low ? n : low;
            } else {
                ring = n > ring ? n : ring;
            }
        }
    }
    printf("    buggy quads: chase %d, chase swung 30 deg %d, all round %d,"
           " low %d\n",
           chase, swung, ring, low);
    VRX_CHECK((levels & (levels - 1)) != 0, "shading: several levels");
    VRX_CHECK(chase <= 30, "chase view: about 30 quads or fewer");
    VRX_CHECK(swung <= 33, "chase view swung: at most the saloons' worst");
    VRX_CHECK(ring <= 40 && low <= 40, "any view: at most 40 quads");
}

/* The buggy's wheels stand free (D-BUG-20): drawn whole (the inner ring at
 * the wheel's own half width, not cut at a body side) and where the
 * suspension puts them, within the buggy's own travel. Seen from the
 * right, above: the top corners of both rings of the right wheels. */
VRX_TEST(buggy_wheels_drawn_whole)
{
    static vrx_quad storage[200];
    vrx_render_scene scene;
    vrx_view view;
    fx32 cg = vrx_car_model_get(VRX_CAR_BUGGY)->cg_height;
    int pass, w, side, i, k, n, found_all = 1;

    for (pass = 0; pass < 3; pass++) {
        buggy_scene(&scene, 0);
        if (pass == 1) { /* bump; beyond the stop, clamped */
            scene.wheel_suspension[1] = 0;
            scene.wheel_suspension[3] = fx32_from_float(0.30f);
        } else if (pass == 2) { /* droop; beyond the stop, clamped */
            scene.wheel_suspension[1] = fx32_from_float(0.70f);
            scene.wheel_suspension[3] = VRX_ONE;
        }
        scene.camera_position[0] = fx32_from_float(7.5f);
        scene.camera_position[1] = cg + fx32_from_float(2.8f);
        scene.camera_target[1] = cg;
        n = buggy_quads(&scene, storage, 200);
        vrx_view_set(&view, &scene);
        for (w = 1; w < 4; w += 2) {
            vrx_car_wheel_geom g;
            fx32 len = scene.wheel_suspension[w], cy;

            vrx_car_model_wheel(VRX_CAR_BUGGY, w, &g);
            len = len < g.sus_min ? g.sus_min
                  : len > g.sus_max ? g.sus_max : len;
            cy = g.mount.y - (len - g.radius);
            for (side = -1; side <= 1; side += 2) {
                vrx_view_vertex v;
                int found = 0;

                vrx_view_point(&view, g.mount.x + side * g.half_width,
                               cg + cy + g.radius, g.mount.z, &v);
                for (i = 0; i < n && !found; i++) {
                    if (VRX_COLOR_BASE(storage[i].color) != VRX_COLOR_TYRE) {
                        continue;
                    }
                    for (k = 0; k < 4; k++) {
                        if (abs(storage[i].v[k][0] - v.sx) <= 1 &&
                            abs(storage[i].v[k][1] - v.sy) <= 1) {
                            found = 1;
                        }
                    }
                }
                if (!found) {
                    printf("    pass %d wheel %d side %d: corner not drawn\n",
                           pass, w, side);
                }
                found_all &= found;
            }
        }
    }
    VRX_CHECK(found_all, "both rings at full width, at the suspension");
}
/* The quad lists of the first 15 s of the race, six cars close together, as
 * recorded before the drawing was made faster (D-S5-27): the same quads in
 * the same order. Re-pin only with a change that is meant to be seen.
 * Re-pinned for the close chase camera (D-CAM-1, was 0x898784d2) and for the
 * owner's car shapes (D-CAR-8, was 0x865022ce) and for the brake lights
 * (D-BRK-1, was 0xf20dac06: still that with the lights kept off) and for the
 * finer saloons (D-CAR-9/10, was 0x45738b9a). */
#define RACE_QUADS_HASH 0xa1d89dc6u

VRX_TEST(quads_race_start_lists)
{
    static vrx_race race;
    static vrx_quad storage[700];
    static vrx_render_scene opp[VRX_RACE_MAX_OPPONENTS], scene;
    static vrx_car_spin spin[VRX_RACE_MAX_CARS];
    vrx_chase_camera_fx camera;
    uint32_t h = 2166136261u;
    int i, k, dropped = 0;

    vrx_track_init(vrx_track_circuit_v1, VRX_TRACK_CIRCUIT_V1_COUNT);
    vrx_race_start(&race, 6, 5, VRX_RACE_LAPS_DEFAULT);
    vrx_scenery_init();
    vrx_road_quads_init();
    vrx_chase_camera_fx_reset(&camera);
    memset(spin, 0, sizeof spin);
    while (race.player.tick < VRX_DETERMINISM_RACE_TICKS) {
        vrx_quad_list list;
        vrx_sim_input in;
        vrx_view view;

        vrx_determinism_drive(&race.player, &in);
        vrx_race_step(&race, &in);
        if (race.player.tick % 2 != 0) {
            continue;
        }
        vrx_scene_set_car(&scene, &race.player);
        scene.flat_shading = 1;
        vrx_chase_camera_fx_update(&camera, &race.player, &scene);
        vrx_view_set(&view, &scene);
        vrx_quad_list_init(&list, storage, 700);
        vrx_road_quads_add(&list, &view, race.player.track_hint);
        for (i = 0; i < VRX_RACE_MAX_OPPONENTS; i++) {
            vrx_scene_set_body(&opp[i], vrx_race_body(&race, i + 1),
                               race.player.tick);
            opp[i].car_model = (1 + i) % VRX_CAR_SALOON_COUNT;
            opp[i].flat_shading = 1;
            opp[i].car_braking = vrx_race_braking(&race, i + 1);
            vrx_car_spin_update(&spin[i + 1], &opp[i]);
        }
        vrx_object_quads_set_opponents(opp, spin + 1, VRX_RACE_MAX_OPPONENTS);
        vrx_car_spin_update(&spin[0], &scene);
        vrx_object_quads_add(&list, &view, &scene, &spin[0],
                             race.player.track_hint);
        dropped += list.dropped;
        for (i = 0; i < list.count; i++) {
            for (k = 0; k < 8; k++) {
                h = (h ^ (uint16_t)storage[i].v[k >> 1][k & 1]) * 16777619u;
            }
            h = (h ^ storage[i].color) * 16777619u;
        }
    }
    vrx_object_quads_set_opponents(NULL, NULL, 0);
    printf("    race start quads %08x\n", (unsigned)h);
    VRX_CHECK(dropped == 0, "lists large enough");
    VRX_CHECK(h == RACE_QUADS_HASH, "same quads as recorded");
}

/* Mesh corners in centimetres land where vrx_view_point puts them, to a
 * millimetre (64 of 65536) and a pixel. */
VRX_TEST(quads_mesh_points)
{
    vrx_render_scene scene;
    fx32 origin[3] = { 30 * VRX_ONE, VRX_ONE, 40 * VRX_ONE };
    int16_t p[8][3];
    int turn, i, far_off = 0, codes = 0;

    memset(&scene, 0, sizeof scene);
    scene.camera_position[1] = 3 * VRX_ONE;
    scene.camera_pitch = (fx_turn)-1500;
    for (i = 0; i < 8; i++) {
        p[i][0] = i & 1 ? 1500 : -1500;
        p[i][1] = i & 2 ? 900 : 0;
        p[i][2] = i & 4 ? 1250 : -1250;
    }
    for (turn = 0; turn < 64; turn++) {
        vrx_view_vertex v[8], want;
        vrx_frame frame;
        vrx_view view;

        scene.camera_yaw = (fx_turn)(turn * 1024);
        scene.camera_zoom = turn & 1 ? 2 * VRX_ONE : 0;
        vrx_view_set(&view, &scene);
        vrx_frame_set_cm(&frame, &view);
        vrx_frame_move(&frame, &view, origin[0], origin[1], origin[2]);
        for (i = 0; i < 8; i++) {
            vrx_frame_point(&frame, p[i][0], p[i][1], p[i][2], &v[i]);
            vrx_view_point(&view, origin[0] + p[i][0] * VRX_ONE / 100,
                           origin[1] + p[i][1] * VRX_ONE / 100,
                           origin[2] + p[i][2] * VRX_ONE / 100, &want);
            far_off += abs(v[i].x - want.x) > 64 || abs(v[i].y - want.y) > 64 ||
                       abs(v[i].z - want.z) > 64;
            codes += v[i].code != want.code;
            if (((v[i].code | want.code) & VRX_CODE_CLIP) == 0) {
                far_off += abs(v[i].sx - want.sx) > 1 ||
                           abs(v[i].sy - want.sy) > 1;
            }
        }
    }
    VRX_CHECK(far_off == 0, "mesh corners where single points go");
    VRX_CHECK(codes == 0, "same outcodes");
}

/* The cars drawn apart (D-SFD-2) and put into their gaps: the very list that
 * drawing them in place gives, on every circuit. */
VRX_TEST(quads_cars_apart)
{
    static vrx_race race;
    static vrx_quad whole[1400], rest[1400], cars[400], joined[1400];
    static vrx_render_scene opp[VRX_RACE_MAX_OPPONENTS], scene;
    static vrx_car_spin spin[VRX_RACE_MAX_CARS];
    int c, i, back, pictures = 0, different = 0, dropped = 0;

    for (c = 0; c < VRX_CIRCUIT_COUNT; c++) {
        vrx_chase_camera_fx camera;

        vrx_circuit_load(c);
        vrx_race_start(&race, 6, 5, VRX_RACE_LAPS_DEFAULT);
        vrx_road_quads_init();
        vrx_chase_camera_fx_reset(&camera);
        memset(spin, 0, sizeof spin);
        while (race.player.tick < VRX_DETERMINISM_RACE_TICKS) {
            vrx_sim_input in;

            vrx_determinism_drive(&race.player, &in);
            vrx_race_step(&race, &in);
            if (race.player.tick % 10 != 0) {
                continue;
            }
            for (i = 0; i < VRX_RACE_MAX_OPPONENTS; i++) {
                vrx_scene_set_body(&opp[i], vrx_race_body(&race, i + 1),
                                   race.player.tick);
                opp[i].car_model = i % VRX_CAR_MODEL_COUNT;
                opp[i].flat_shading = 1;
                vrx_car_spin_update(&spin[i + 1], &opp[i]);
            }
            vrx_object_quads_set_opponents(opp, spin + 1,
                                           VRX_RACE_MAX_OPPONENTS);
            vrx_scene_set_car(&scene, &race.player);
            scene.flat_shading = 1;
            vrx_car_spin_update(&spin[0], &scene);
            vrx_chase_camera_fx_update(&camera, &race.player, &scene);
            for (back = 0; back < 2; back++) {
                int near_segment = race.player.track_hint, n = 0, from = 0;
                vrx_quad_list list, others;
                vrx_cars_apart apart;
                vrx_view view;

                if (back) {
                    vrx_camera_look_back(&scene);
                }
                vrx_view_set(&view, &scene);
                view.back = back;
                vrx_quad_list_init(&list, whole, 1400);
                vrx_object_quads_add(&list, &view, &scene, &spin[0],
                                     near_segment);
                vrx_quad_list_init(&others, rest, 1400);
                vrx_quad_list_init(&apart.list, cars, 400);
                vrx_cars_apart_begin(&apart, &view, near_segment);
                vrx_cars_apart_draw(&apart, &view, &scene, &spin[0]);
                vrx_object_quads_add(&others, &view, &scene, &spin[0],
                                     near_segment);
                dropped += list.dropped + others.dropped + apart.list.dropped;
                for (i = 0; i <= apart.gaps; i++) {
                    int at = i < apart.gaps ? apart.gap[i].at : others.count;

                    for (; from < at; from++) {
                        joined[n++] = rest[from];
                    }
                    if (i < apart.gaps) {
                        int k = apart.first[apart.gap[i].car];

                        for (; k < apart.first[apart.gap[i].car + 1]; k++) {
                            joined[n++] = cars[k];
                        }
                    }
                }
                different += n != list.count;
                for (i = 0; i < n && i < list.count; i++) {
                    if (memcmp(joined[i].v, whole[i].v, sizeof whole[i].v) !=
                            0 ||
                        joined[i].color != whole[i].color) {
                        different++;
                        break;
                    }
                }
                pictures++;
            }
        }
    }
    vrx_object_quads_set_opponents(NULL, NULL, 0);
    VRX_CHECK(pictures > 0 && dropped == 0, "lists large enough");
    VRX_CHECK(different == 0, "same picture with the cars drawn apart");
}

/* ---- Figure 8 (D-S5-30) ---------------------------------------------- */


/* Parts of a car: where two parts meet, the PC and VDP1 can disagree by a
 * pixel or two. */
static int is_car(int c)
{
    return c == VRX_COLOR_CAR || c == VRX_COLOR_TYRE ||
           (c >= VRX_COLOR_OPPONENT && c < VRX_COLOR_OPPONENT + 5) ||
           (c >= VRX_COLOR_GLASS && c <= VRX_COLOR_HEAD_LIGHT);
}

/* Colours that differ only in what the ground is made of: the Saturn has one
 * flat ground and no banks beside the loops. */
static int ground_kind(int c)
{
    return c == VRX_COLOR_GROUND || c == VRX_COLOR_ROAD + VRX_SURFACE_GRASS;
}

/* A one-lap race of six on the figure 8, the picture behind the player
 * against the PC's depth buffer: up to the bridge, under it, over it. What
 * still differs is the PC's doing: barriers sunk 25 cm into the ground and
 * into the bridge, thin things that share a depth, the road raised a little.
 * In one picture its library wraps a car behind the camera over the bottom
 * rows; a wrong order on the bridge would show in many. */
#define RACE_QUADS_MAX 1400
typedef struct race_picture_result {
    int pictures, spoiled, wrong, samples, dropped, most;
    int paint; /* one road colour for another (marks), not in wrong */
} race_picture_result;

/* Road and the marks on it (D-OFFM-1). Where the two pictures only
 * disagree about these, it is the edge of a mark: the PC lifts the road and
 * each layer of marks a little (seen low, that moves an edge a few rows),
 * and the Saturn draws marks only up to some 40 m ahead. */
static int is_paint(int c)
{
    return c == VRX_COLOR_DIRT || c == VRX_COLOR_MUD ||
           c == VRX_COLOR_ROAD + VRX_SURFACE_DRY_ASPHALT ||
           c == VRX_COLOR_PATCH_LIGHT || c == VRX_COLOR_PATCH_DARK ||
           c == VRX_COLOR_ROAD + VRX_SURFACE_GRAVEL ||
           c == VRX_COLOR_ROAD + VRX_SURFACE_KERBS ||
           c == VRX_COLOR_RUT || c == VRX_COLOR_MUD_RUT ||
           c == VRX_COLOR_DIRT_LIGHT || c == VRX_COLOR_GRAVEL_LIGHT ||
           c == VRX_COLOR_CONCRETE || c == VRX_COLOR_ROAD_LINE ||
           c == VRX_COLOR_SKID;
}

/* A lap with a picture every `every` ticks. */
static void race_pictures(int circuit, int every, race_picture_result *res)
{
    static int pair[VRX_COLOR_COUNT][VRX_COLOR_COUNT];
    static vrx_race race;
    static vrx_quad storage[RACE_QUADS_MAX];
    static vrx_render_scene opp[VRX_RACE_MAX_OPPONENTS], scene;
    static vrx_car_spin spin[VRX_RACE_MAX_CARS];
    vrx_chase_camera_fx camera;
    int i, a, b, dropped = 0, pictures = 0, samples = 0, wrong = 0, most = 0;
    int spoiled = 0, edges = 0;

    vrx_circuit_load(circuit);
    vrx_road_quads_init();
    /* Off-road marks too (D-OFFM-1): drawn with the road here. */
    vrx_road_marks_init_circuit(vrx_circuit_get(circuit)->road_marks,
                                vrx_circuit_get(circuit)->features,
                                vrx_circuit_get(circuit)->feature_count);
    vrx_render_init(NULL);
    {
        /* the cars of the game: buggies on the Sidewinder (buggy-6) */
        uint8_t cars[VRX_RACE_MAX_CARS];

        vrx_circuit_race_cars(circuit, 0, 6, cars);
        vrx_race_start_cars(&race, 6, 5, 1, cars);
    }
    vrx_chase_camera_fx_reset(&camera);
    memset(spin, 0, sizeof spin);
    memset(pair, 0, sizeof pair);
    memset(&scene, 0, sizeof scene);
    while (race.phase != VRX_RACE_FINISHED) {
        vrx_quad_list list;
        vrx_sim_input in;
        vrx_view view;
        int x, y, bad = 0, on_car = 0;

        vrx_determinism_drive(&race.player, &in);
        vrx_race_step(&race, &in);
        if (race.player.tick % 2 != 0) {
            continue;
        }
        vrx_scene_set_car(&scene, &race.player);
        scene.car_model = race.player.vehicle.car;
        vrx_chase_camera_fx_update(&camera, &race.player, &scene);
        if (race.player.tick % (uint32_t)every != 0) {
            continue;
        }
        scene.draw_ground = scene.draw_track = scene.draw_scenery = 1;
        vrx_view_set(&view, &scene);
        vrx_quad_list_init(&list, storage, RACE_QUADS_MAX);
        vrx_road_marks_begin(race.player.track_hint);
        vrx_road_quads_add(&list, &view, race.player.track_hint);
        for (i = 0; i < VRX_RACE_MAX_OPPONENTS; i++) {
            vrx_scene_set_body(&opp[i], vrx_race_body(&race, i + 1),
                               race.player.tick);
            opp[i].car_model = vrx_race_body(&race, i + 1)->car;
        }
        vrx_object_quads_set_opponents(opp, spin + 1, VRX_RACE_MAX_OPPONENTS);
        vrx_object_quads_add(&list, &view, &scene, &spin[0],
                             race.player.track_hint);
        vrx_render_set_opponents(opp, VRX_RACE_MAX_OPPONENTS);
        vrx_render_frame(&scene, g_pc, NULL);
        dropped += list.dropped;
        most = list.count > most ? list.count : most;
        paint(&list);
        for (y = 0; y < VRX_QUADS_HEIGHT; y++) {
            for (x = 0; x < VRX_QUADS_WIDTH; x++) {
                int want = pc_color_safe(x, y), got = g_pic[y][x];

                if (got == VRX_COLOR_SKY && y > vrx_view_horizon(&view)) {
                    got = VRX_COLOR_GROUND;
                }
                if (want < 0) {
                    continue;
                }
                samples++;
                if (want != got && is_paint(want) && is_paint(got)) {
                    edges++;
                    continue;
                }
                if (want != got && !(ground_kind(want) && ground_kind(got)) &&
                    !(is_car(want) && is_car(got)) &&
                    !(is_barrier(want) && barrier_foot(x, y))) {
                    pair[VRX_COLOR_BASE(want)][VRX_COLOR_BASE(got)]++;
                    bad++;
                    on_car += is_car(want);
                }
            }
        }
        pictures++;
        if (bad > 2000) {
            printf("    tick %d segment %d: spoiled, %d wrong, %d of them a "
                   "car on the PC\n", (int)race.player.tick,
                   race.player.track_hint, bad, on_car);
            spoiled++; /* see above */
            continue;
        }
        wrong += bad;
        if (bad > 400) {
            printf("    tick %d segment %d: %d wrong\n",
                   (int)race.player.tick, race.player.track_hint, bad);
        }
    }
    vrx_object_quads_set_opponents(NULL, NULL, 0);
    vrx_render_set_opponents(NULL, 0);
    for (a = 0; a < VRX_COLOR_COUNT; a++) {
        for (b = 0; b < VRX_COLOR_COUNT; b++) {
            if (pair[a][b] > 100) {
                printf("    PC colour %d drawn as %d: %d\n", a, b,
                       pair[a][b]);
            }
        }
    }
    printf("    %d pictures (%d spoiled), up to %d quads; %d of %d pixels "
           "wrong; %d road marks, %d pixels of one for another\n", pictures,
           spoiled, most, wrong, samples, vrx_road_marks_count(), edges);
    res->pictures = pictures;
    res->spoiled = spoiled;
    res->wrong = wrong;
    res->samples = samples;
    res->dropped = dropped;
    res->most = most;
    res->paint = edges;
    vrx_road_marks_init(VRX_ROAD_MARKS_NONE); /* not for the next tests */
}

VRX_TEST(quads_figure_8_matches_the_pc_renderer)
{
    race_picture_result r;

    race_pictures(VRX_CIRCUIT_OFFROAD_8, 30, &r);
    VRX_CHECK(r.dropped == 0 && r.most <= 850, "lists large enough");
    VRX_CHECK(r.spoiled <= 1 && r.wrong * 500 < r.samples,
              "same picture as the PC");
    VRX_CHECK(r.paint * 100 < r.samples, "the road marks too, but at edges");
}

/* The same lap on the Sidewinder (D-SW-7, D-SW-8). Measured 2026-12-21:
 * 26802 of 8086835 pixels (0.33 %; 26925 before crests hid cars). What
 * differs: thin lines at the road edge (the PC raises its road), the PC's
 * earth banks beside the humps, barriers seen through a crest,
 * the road pieces of 2 segments (0.9 m) near the car. */
/* buggy-6 (D-BUG-6): six buggies race here now. Their open frames cover
 * less of the road, so more mark edges show: 105307 of 8740184 pixels of
 * one mark for another (1.20 %; 87172 = 1.0 % with saloons drawn on the
 * same lap). Limit 1.5 %. */
/* buggy-9 (D-BUG-8): with the opponents flying, the test driver's lap
 * meets them differently and twice ends against the barrier (ticks 3000
 * and 4650): the camera at the wall, where the PC and the Saturn differ
 * as in the one spoiled picture before. Two allowed.
 * D-CST-1: countersteering, the driver's lap touches the barrier elsewhere
 * and three pictures (2220, 2280, 4110) fall within 0.7 s of that. Three
 * allowed. */
VRX_TEST(quads_sidewinder_matches_the_pc_renderer)
{
    race_picture_result r;

    race_pictures(VRX_CIRCUIT_SIDEWINDER, 30, &r);
    VRX_CHECK(r.dropped == 0 && r.most <= 600, "lists large enough");
    VRX_CHECK(r.spoiled <= 3 && r.wrong * 250 < r.samples,
              "the same picture as the PC but beyond the crests");
    VRX_CHECK(r.paint * 200 < r.samples * 3,
              "the road marks too, but at edges");
}

/* The same lap on the asphalt circuits with relief (D-ASP-4). Measured
 * 2026-12-22: up to 793 and 871 quads (the Saturn has room for 1400), under
 * 0.07 % of pixels wrong, 1.3 and 0.9 % at the edges of marks. Two pictures
 * on each are spoiled, every wrong pixel in them a car the PC's library
 * wraps over the picture (see above). With the large scenery (D-SCN-1),
 * 2026-12-23, which these pictures check too, shades included: up to 832
 * and 800 quads, 0.08 and 0.11 % wrong; the test circuit up to 410 and
 * 0.02 %. */
VRX_TEST(quads_asphalt_circuits_match_the_pc_renderer)
{
    race_picture_result r;

    race_pictures(VRX_CIRCUIT_TEST, 90, &r);
    VRX_CHECK(r.dropped == 0 && r.most <= 700, "lists large enough");
    VRX_CHECK(r.spoiled == 0 && r.wrong * 500 < r.samples,
              "test circuit: same picture as the PC");
    race_pictures(VRX_CIRCUIT_MAPLE_VALLEY, 90, &r);
    VRX_CHECK(r.dropped == 0 && r.most <= 950, "lists large enough");
    VRX_CHECK(r.spoiled <= 2 && r.wrong * 500 < r.samples,
              "Maple Valley: same picture as the PC");
    VRX_CHECK(r.paint * 200 < 3 * r.samples, "the road marks too, but at edges");
    race_pictures(VRX_CIRCUIT_TRIAL_MOUNTAIN, 90, &r);
    VRX_CHECK(r.dropped == 0 && r.most <= 950, "lists large enough");
    VRX_CHECK(r.spoiled <= 2 && r.wrong * 500 < r.samples,
              "Trial Mountain: same picture as the PC");
    VRX_CHECK(r.paint * 200 < 3 * r.samples, "the road marks too, but at edges");
}

/* ---- Camera switch (D-CAMSW-1..3) ------------------------------------ */

/* The fixed-point top-down camera follows the float one, both ways of
 * turning, through the scripted run and a lap of the test driver. */
VRX_TEST(quads_top_camera_matches_float)
{
    int turn;

    vrx_track_init(vrx_track_circuit_v1, VRX_TRACK_CIRCUIT_V1_COUNT);
    for (turn = 0; turn < 2; turn++) {
        vrx_sim_state sim;
        vrx_sim_input in;
        vrx_top_camera ref;
        vrx_top_camera_fx cam;
        vrx_render_scene want, got;
        float pos = 0.0f, yaw = 0.0f;
        int run;
        uint32_t t;

        vrx_top_camera_reset(&ref);
        vrx_top_camera_fx_reset(&cam);
        memset(&want, 0, sizeof want);
        memset(&got, 0, sizeof got);
        for (run = 0; run < 2; run++) {
            vrx_sim_reset(&sim);
            for (t = 0; t < 2800; t++) {
                int16_t dyaw;

                if (run == 0) {
                    vrx_determinism_input(t, &in);
                } else {
                    vrx_determinism_drive(&sim, &in);
                }
                vrx_sim_step(&sim, &in);
                if (t % 5 == 3) {
                    continue;
                }
                vrx_top_camera_update(&ref, &sim, (vrx_top_turn)turn, &want);
                vrx_top_camera_fx_update(&cam, &sim, (vrx_top_turn)turn,
                                         &got);
                pos = max_diff(want.camera_position, got.camera_position,
                               pos);
                dyaw = (int16_t)(want.camera_yaw - got.camera_yaw);
                yaw = fmaxf(yaw, fabsf((float)dyaw) * 360.0f / 65536.0f);
            }
        }
        printf("    top camera (%s): %.4f m, %.3f deg from the float one\n",
               turn ? "turning" : "north up", (double)pos, (double)yaw);
        VRX_CHECK(pos < 0.05f, "position within 5 cm all the way");
        VRX_CHECK(yaw < 0.2f, "heading within 0.2 degrees");
        VRX_CHECK(got.camera_pitch == want.camera_pitch &&
                      got.camera_look_at == 0,
                  "same pitch, no look-at");
    }
}

/* Same fit as the float whole-circuit camera with the PC's picture band,
 * on both circuits and in both styles. */
VRX_TEST(quads_overview_matches_float)
{
    static const vrx_overview_band pc = {
        (fx32)(0.95f * 65536.0f), (fx32)((240.0f - 72.0f) / 320.0f * 65536.0f),
        (fx32)((240.0f - 400.0f) / 320.0f * 65536.0f)
    };
    int circuit, style;

    for (circuit = 0; circuit < VRX_CIRCUIT_COUNT; circuit++) {
        vrx_circuit_load(circuit);
        for (style = 0; style < VRX_OVERVIEW_STYLE_COUNT; style++) {
            vrx_overview_camera ref;
            vrx_overview_fx cam;
            float pos, target, dist = 0.0f;
            int k;

            vrx_overview_camera_fit(&ref, style);
            vrx_overview_fx_fit(&cam, style, &pc);
            pos = max_diff(ref.position, cam.position, 0.0f);
            target = max_diff(ref.target, cam.target, 0.0f);
            for (k = 0; k < 3; k++) {
                float d = fx32_to_float(ref.position[k] - ref.target[k]);
                dist += d * d;
            }
            dist = sqrtf(dist);
            printf("    overview %d/%d: %.0f m away, camera %.3f m, "
                   "target %.3f m from the float fit\n", circuit, style,
                   (double)dist, (double)pos, (double)target);
            VRX_CHECK(cam.valid, "fitted");
            VRX_CHECK(pos < 0.005f * dist + 0.5f && target < 0.5f,
                      "within half a percent of the distance");
        }
    }
    vrx_circuit_load(VRX_CIRCUIT_TEST);
}

/* Under the top-down and whole-circuit cameras the Saturn's lists hold the
 * player's car, all opponents and the barrier: the cull that knows only
 * level cameras would drop what is below and behind. */
VRX_TEST(quads_steep_cameras_show_the_cars)
{
    static vrx_quad storage[2000];
    static const vrx_overview_band sat = { 62259, 42121, -30247 };
    vrx_race race;
    vrx_sim_input in;
    vrx_render_scene scene, opp[VRX_RACE_MAX_OPPONENTS];
    vrx_car_spin spin, opp_spin[VRX_RACE_MAX_OPPONENTS];
    int circuit, mode;

    for (circuit = 0; circuit < VRX_CIRCUIT_COUNT; circuit++) {
        uint32_t t;

        vrx_circuit_load(circuit);
        vrx_road_quads_init();
        vrx_race_start(&race, 6, 5, 3);
        for (t = 0; t < 1200; t++) {
            vrx_determinism_drive(&race.player, &in);
            vrx_race_step(&race, &in);
        }
        for (mode = VRX_CAMERA_TOP_NORTH; mode < VRX_CAMERA_MODE_COUNT;
             mode++) {
            vrx_top_camera_fx top;
            vrx_overview_fx ov;
            vrx_quad_list list, alone;
            vrx_view view;
            vrx_view_vertex v;
            int i, n = race.car_count - 1, cars;

            memset(&scene, 0, sizeof scene);
            memset(&spin, 0, sizeof spin);
            memset(opp_spin, 0, sizeof opp_spin);
            vrx_scene_set_car(&scene, &race.player);
            if (mode <= VRX_CAMERA_TOP_TURN) {
                vrx_top_camera_fx_reset(&top);
                vrx_top_camera_fx_update(&top, &race.player,
                                         mode == VRX_CAMERA_TOP_TURN
                                             ? VRX_TOP_ROTATE
                                             : VRX_TOP_FIXED,
                                         &scene);
            } else {
                vrx_overview_fx_fit(&ov, mode == VRX_CAMERA_MAP
                                             ? VRX_OVERVIEW_STRAIGHT
                                             : VRX_OVERVIEW_TILTED,
                                    &sat);
                vrx_overview_fx_apply(&ov, &scene);
            }
            vrx_view_set(&view, &scene);
            VRX_CHECK(view.steep, "a steep view");
            VRX_CHECK(vrx_view_horizon(&view) == 0, "no sky");
            for (i = 0; i < n; i++) {
                memset(&opp[i], 0, sizeof opp[i]);
                vrx_scene_set_body(&opp[i], vrx_race_body(&race, i + 1),
                                   race.player.tick);
                vrx_view_point(&view, opp[i].car_position[0],
                               opp[i].car_position[1],
                               opp[i].car_position[2], &v);
            }
            /* Count the car quads alone, then the whole list must hold at
             * least that many more than the scenery alone. */
            cars = 0;
            vrx_quad_list_init(&alone, storage, 2000);
            vrx_car_quads_add(&alone, &view, &scene, &spin);
            VRX_CHECK(alone.count > 0, "the player's car is drawn");
            for (i = 0; i < n; i++) {
                int before = alone.count;

                vrx_view_point(&view, opp[i].car_position[0],
                               opp[i].car_position[1],
                               opp[i].car_position[2], &v);
                if (v.code & (VRX_CODE_CLIP | VRX_CODE_LEFT | VRX_CODE_RIGHT |
                              VRX_CODE_ABOVE | VRX_CODE_BELOW)) {
                    continue; /* off the picture */
                }
                vrx_car_quads_add(&alone, &view, &opp[i], &opp_spin[i]);
                cars += alone.count > before;
            }
            vrx_object_quads_set_opponents(NULL, NULL, 0);
            vrx_quad_list_init(&list, storage, 2000);
            vrx_object_quads_add(&list, &view, &scene, &spin,
                                 race.player.track_hint);
            {
                int scenery_only = list.count;

                vrx_object_quads_set_opponents(opp, opp_spin, n);
                vrx_quad_list_init(&list, storage, 2000);
                vrx_object_quads_add(&list, &view, &scene, &spin,
                                     race.player.track_hint);
                vrx_object_quads_set_opponents(NULL, NULL, 0);
                printf("    circuit %d, %s: %d of %d opponents in view, "
                       "%u quads (%d without them)\n", circuit,
                       vrx_camera_mode_name(mode), cars, n,
                       (unsigned)list.count, scenery_only);
                VRX_CHECK(list.dropped == 0, "nothing dropped");
                VRX_CHECK(list.count > scenery_only || cars == 0,
                          "the opponents in view are drawn");
                if (mode >= VRX_CAMERA_CIRCUIT) {
                    VRX_CHECK(cars == n, "the whole field in view");
                }
            }
            vrx_quad_list_init(&list, storage, 2000);
            vrx_road_quads_add(&list, &view, race.player.track_hint);
            VRX_CHECK(list.count > 0, "the road is drawn");
        }
    }
    vrx_circuit_load(VRX_CIRCUIT_TEST);
}

VRX_TEST(camera_modes_cycle)
{
    int m = VRX_CAMERA_CHASE, i;

    for (i = 0; i < VRX_CAMERA_MODE_COUNT; i++) {
        VRX_CHECK(vrx_camera_mode_from_name(vrx_camera_mode_name(m)) == m,
                  "names round-trip");
        m = vrx_camera_mode_next(m);
    }
    VRX_CHECK(m == VRX_CAMERA_CHASE, "back to the chase camera");
    VRX_CHECK(vrx_camera_mode_from_name("nope") == -1, "unknown name");
}

const vrx_test_case vrx_quads_tests[] = {
    { "quads: Sidewinder matches the PC renderer",
      quads_sidewinder_matches_the_pc_renderer },
    { "quads: asphalt circuits match the PC renderer",
      quads_asphalt_circuits_match_the_pc_renderer },
    { "quads: figure 8 matches the PC renderer",
      quads_figure_8_matches_the_pc_renderer },
    { "quads: race start lists as recorded", quads_race_start_lists },
    { "quads: mesh corners", quads_mesh_points },
    { "quads: cars drawn apart, same picture", quads_cars_apart },
    { "quads: camera matches the float camera", quads_camera_matches_float },
    { "quads: projection matches float", quads_projection_matches_float },
    { "quads: horizon matches float", quads_horizon_matches_float },
    { "quads: clipping matches ray casting",
      quads_clipping_matches_ray_casting },
    { "quads: road matches the track", quads_road_matches_the_track },
    { "quads: picture matches the PC renderer",
      quads_picture_matches_the_pc_renderer },
    { "quads: list is bounded", quads_list_is_bounded },
    { "quads: double resolution", quads_double_resolution },
    { "cars: models are convex and split by planes",
      cars_models_are_convex_and_split },
    { "cars: quads within the budget", cars_quads_within_budget },
    { "cars: brake lights", car_brake_lights },
    { "buggy: convex and split by planes", buggy_model_is_convex_and_split },
    { "buggy: quads within the budget", buggy_quads_within_budget },
    { "buggy: wheels drawn whole", buggy_wheels_drawn_whole },
    { "quads: top camera matches the float one",
      quads_top_camera_matches_float },
    { "quads: whole-circuit fit matches the float one",
      quads_overview_matches_float },
    { "quads: steep cameras show the cars", quads_steep_cameras_show_the_cars },
    { "camera: modes cycle", camera_modes_cycle },
};
const int vrx_quads_count = (int)(sizeof(vrx_quads_tests) /
                                  sizeof(vrx_quads_tests[0]));
