/* S3d suite (12): telemetry snapshot, debug view, scenery, memory
 * accounting and the overlay they draw with (D-S3-33, D-S3-43..47). */

#include "test_harness.h"

#include <string.h>

#include "core/vrx_sim.h"
#include "graphics/vrx_debug_view.h"
#include "graphics/vrx_overlay.h"
#include "graphics/vrx_render.h"
#include "math/fx_trig.h"
#include "physics/vrx_physics.h"
#include "world/track_circuit_v1.h"
#include "world/vrx_scenery.h"
#include "world/vrx_track.h"

#define FB_SIZE (VRX_RENDER_WIDTH * VRX_RENDER_HEIGHT * \
                 VRX_RENDER_BYTES_PER_PIXEL)
static uint8_t fb[FB_SIZE];
static uint8_t fb_ref[FB_SIZE];

/* Throttle, then brake, with a steering sweep: drive, coast, slide. */
static vrx_sim_input script(int tick)
{
    vrx_sim_input in = { VRX_ZERO, VRX_ZERO, VRX_ZERO };
    in.throttle = tick < 400 ? VRX_ONE : VRX_ZERO;
    in.brake = tick >= 500 ? VRX_ONE : VRX_ZERO;
    in.steering = tick > 200 ? (fx32)((tick % 160) - 80) * 25 : VRX_ZERO;
    return in;
}

VRX_TEST(telemetry_does_not_change_the_step)
{
    static vrx_sim_state a, b;
    vrx_sim_telemetry t;
    int i, same = 1;

    vrx_track_init(vrx_track_circuit_v1, VRX_TRACK_CIRCUIT_V1_COUNT);
    vrx_sim_reset(&a); /* memset inside: padding is equal too */
    vrx_sim_reset(&b);
    for (i = 0; i < 700; i++) {
        vrx_sim_input in = script(i);
        memset(&t, i & 0xFF, sizeof t); /* garbage in must not matter */
        vrx_sim_step(&a, &in);
        vrx_sim_step_telemetry(&b, &in, &t);
        if (memcmp(&a, &b, sizeof a) != 0) {
            same = 0;
        }
    }
    VRX_CHECK(same, "700 ticks bit-identical with and without telemetry");
}

VRX_TEST(telemetry_values_are_physical)
{
    vrx_sim_state s;
    vrx_sim_telemetry t;
    vrx_sim_input in = { VRX_ZERO, VRX_ZERO, VRX_ZERO };
    float load = 0.0f, fx = 0.0f, front, rear;
    int i;

    vrx_sim_reset(&s);
    vrx_sim_step_telemetry(&s, &in, &t);
    for (i = 0; i < 4; i++) {
        load += fx32_to_float(t.wheel[i].load);
        VRX_CHECK(t.wheel[i].in_contact == 1, "parked wheel on the ground");
        VRX_CHECK(t.wheel[i].suspension_travel ==
                  VRX_PHYS_SUS_FREE - t.wheel[i].suspension_length &&
                  t.wheel[i].suspension_travel > 0, "parked spring compressed");
        VRX_CHECK(t.wheel[i].suspension_length ==
                  s.vehicle.suspension_length[i], "length matches the state");
    }
    /* 1200 kg * 9.81 = 11772 N */
    VRX_CHECK(load > 11700.0f && load < 11850.0f, "loads carry the car");

    /* Braking from speed: force backward, load moves to the front. */
    in.throttle = VRX_ONE;
    for (i = 0; i < 180; i++) {
        vrx_sim_step(&s, &in);
    }
    in.throttle = VRX_ZERO;
    in.brake = VRX_ONE;
    for (i = 0; i < 20; i++) {
        vrx_sim_step_telemetry(&s, &in, &t);
    }
    for (i = 0; i < 4; i++) {
        fx += fx32_to_float(t.wheel[i].fx);
    }
    front = fx32_to_float(t.wheel[0].load) + fx32_to_float(t.wheel[1].load);
    rear = fx32_to_float(t.wheel[2].load) + fx32_to_float(t.wheel[3].load);
    VRX_CHECK(fx < -5000.0f, "brake force points backward");
    VRX_CHECK(t.wheel[0].slip_velocity < 0, "braked wheel turns slower");
    VRX_CHECK(front > rear + 1000.0f, "braking loads the front axle");

    /* Airborne: no contact, no force. */
    vrx_sim_reset(&s);
    s.vehicle.position[1] = fx32_from_int(3);
    vrx_sim_step_telemetry(&s, &in, &t);
    for (i = 0; i < 4; i++) {
        VRX_CHECK(!t.wheel[i].in_contact && t.wheel[i].load == 0 &&
                  t.wheel[i].fx == 0 && t.wheel[i].fy == 0,
                  "airborne wheel carries nothing");
    }
}

VRX_TEST(overlay_clips_and_scales)
{
    vrx_rgb c = { 1, 2, 3 };
    int i, n = 0;

    /* Off-screen and empty draws must be safe. */
    memset(fb, 0, sizeof fb);
    vrx_overlay_text(fb, -3, -3, 2, c, "EDGE");
    vrx_overlay_text(fb, VRX_RENDER_WIDTH - 4, VRX_RENDER_HEIGHT - 4, 3, c,
                     "edge \x7f");
    memset(fb, 0, sizeof fb);
    vrx_overlay_rect(fb, VRX_RENDER_WIDTH + 5, 0, 10, 10, c);
    vrx_overlay_rect(fb, 10, 10, -5, 5, c);
    vrx_overlay_rect(fb, VRX_RENDER_WIDTH - 2, VRX_RENDER_HEIGHT - 3, 50, 50,
                     c);
    for (i = 0; i < FB_SIZE; i += 3) {
        n += fb[i] == 1 && fb[i + 1] == 2 && fb[i + 2] == 3;
    }
    VRX_CHECK(n == 6, "rectangles clipped to the grid");
    VRX_CHECK(vrx_overlay_text_width("AB", 2) == 22, "text width");
}

VRX_TEST(debug_view_draws_inside_its_panel)
{
    vrx_sim_state s;
    vrx_sim_telemetry t;
    vrx_sim_input in = { VRX_ONE, VRX_ZERO, VRX_ZERO };
    vrx_debug_perf perf = { 99999, 99999, 999999 };
    vrx_render_memory mem;
    int x, y, outside = 0, text = 0, i;

    vrx_sim_reset(&s);
    for (i = 0; i < 60; i++) {
        vrx_sim_step_telemetry(&s, &in, &t);
    }
    /* Widest plausible values must still fit the panel. */
    for (i = 0; i < 4; i++) {
        t.wheel[i].load = VRX_PHYS_LOAD_MAX;
        t.wheel[i].fx = -VRX_PHYS_LOAD_MAX;
        t.wheel[i].slip_angle = -32768;
    }
    vrx_render_memory_get(&mem);
    memset(fb, 7, sizeof fb);
    vrx_debug_view_draw(fb, &s, &t, &perf, &mem);
    for (y = 0; y < VRX_RENDER_HEIGHT; y++) {
        for (x = 0; x < VRX_RENDER_WIDTH; x++) {
            const uint8_t *p = &fb[(y * VRX_RENDER_WIDTH + x) * 3];
            int in_panel = x >= VRX_DEBUG_VIEW_X && y >= VRX_DEBUG_VIEW_Y &&
                           x < VRX_DEBUG_VIEW_X + VRX_DEBUG_VIEW_W &&
                           y < VRX_DEBUG_VIEW_Y + VRX_DEBUG_VIEW_H;
            if (!in_panel && (p[0] != 7 || p[1] != 7 || p[2] != 7)) {
                outside++;
            }
            text += in_panel && p[0] == 230;
        }
    }
    VRX_CHECK(outside == 0, "nothing drawn outside the panel");
    VRX_CHECK(text > 1500, "text drawn in the panel");

    /* A changed value changes the picture. */
    memcpy(fb_ref, fb, sizeof fb);
    t.wheel[3].fy += fx32_from_int(500);
    vrx_debug_view_draw(fb, &s, &t, &perf, &mem);
    VRX_CHECK(memcmp(fb, fb_ref, sizeof fb) != 0, "panel follows the values");
}

/* Metres from p to the nearest road edge, over all segments. */
static float edge_distance(vrx_scenery_point p)
{
    const vrx_track_segment *seg = vrx_track_segments();
    int n = vrx_track_get()->header.segment_count, i;
    float best = 1e9f;
    for (i = 0; i < n; i++) {
        fx_vec3 d = { p.x - seg[i].center[0], 0, p.z - seg[i].center[2] };
        float e = fx32_to_float(fx_vec3_len(d)) -
                  fx32_to_float(seg[i].width) / 2.0f;
        if (e < best) {
            best = e;
        }
    }
    return best;
}

VRX_TEST(scenery_stays_outside_the_boundary)
{
    static vrx_scenery first;
    const vrx_scenery *s;
    int side, i, kept = 0, bad = 0;

    vrx_track_init(vrx_track_circuit_v1, VRX_TRACK_CIRCUIT_V1_COUNT);
    VRX_CHECK(vrx_scenery_init() == 1, "scenery placed");
    s = vrx_scenery_get();
    VRX_CHECK(s != NULL, "scenery available");
    if (s == NULL) {
        return;
    }
    for (side = 0; side < 2; side++) {
        for (i = 0; i < s->post_count; i++) {
            if (s->post_ok[side][i]) {
                kept++;
                bad += edge_distance(s->post[side][i]) < 8.7f;
            }
        }
    }
    VRX_CHECK(bad == 0, "barrier posts ~9 m beyond every road edge");
    VRX_CHECK(s->post_count == 128 && kept == 256, "barrier has no gaps");

    for (i = 0; i < s->tree_count; i++) {
        vrx_scenery_point p = { s->tree[i].x, s->tree[i].z };
        bad += edge_distance(p) < 12.5f; /* minus 1.5 m crown = 11 m */
    }
    VRX_CHECK(s->tree_count >= 15 && bad == 0, "trees clear of the road");
    VRX_CHECK(s->has_gantry && edge_distance(s->gantry[0]) > 11.0f &&
              edge_distance(s->gantry[1]) > 11.0f, "gantry legs clear");
    /* Start line: across segment 0, from x = -6 to +6, z 0..1. */
    VRX_CHECK(s->line[0].x < fx32_from_float(-5.9f) &&
              s->line[1].x > fx32_from_float(5.9f) &&
              s->line[2].z > fx32_from_float(0.9f), "start line spans the road");

    first = *s;
    vrx_scenery_init();
    VRX_CHECK(memcmp(&first, vrx_scenery_get(), sizeof first) == 0,
              "placement is repeatable");
}

VRX_TEST(scenery_drops_pieces_on_a_tight_track)
{
    /* Two straights 22 m apart: the infield has no room for a barrier. */
#define M(m) ((fx32)((m) * 65536))
    static const vrx_track_cp cps[8] = {
        { { 0, 0, 0 }, M(12), 0, 0 },
        { { 0, 0, M(60) }, M(12), 0, 0 },
        { { 0, 0, M(120) }, M(12), 0, 0 },
        { { M(-11), 0, M(131) }, M(12), 0, 0 },
        { { M(-22), 0, M(120) }, M(12), 0, 0 },
        { { M(-22), 0, M(60) }, M(12), 0, 0 },
        { { M(-22), 0, 0 }, M(12), 0, 0 },
        { { M(-11), 0, M(-11) }, M(12), 0, 0 }
    };
#undef M
    const vrx_scenery *s;
    int side, i, kept[2] = { 0, 0 }, bad = 0;

    VRX_CHECK(vrx_track_init(cps, 8) == 128, "tight track built");
    vrx_scenery_init();
    s = vrx_scenery_get();
    if (s != NULL) {
        for (side = 0; side < 2; side++) {
            for (i = 0; i < s->post_count; i++) {
                if (s->post_ok[side][i]) {
                    kept[side]++;
                    bad += edge_distance(s->post[side][i]) < 8.7f;
                }
            }
        }
    }
    VRX_CHECK(bad == 0, "no kept post stands on the road");
    /* This loop turns left, so the infield is the left side. */
    VRX_CHECK(kept[0] == 0, "infield posts all dropped");
    VRX_CHECK(kept[1] > 40, "outer barrier kept");

    /* Leave the standard circuit behind for later tests. */
    vrx_track_init(vrx_track_circuit_v1, VRX_TRACK_CIRCUIT_V1_COUNT);
    vrx_scenery_init();
}

VRX_TEST(scenery_renders_only_when_asked)
{
    vrx_render_scene scene;
    int i, sky = 0, barrier = 0, black = 0;

    vrx_track_init(vrx_track_circuit_v1, VRX_TRACK_CIRCUIT_V1_COUNT);
    vrx_scenery_init();
    memset(&scene, 0, sizeof scene);
    scene.car_position[1] = VRX_PHYS_CG_HEIGHT;
    scene.draw_ground = scene.draw_track = scene.camera_follow = 1;
    vrx_render_init(NULL);
    vrx_render_frame(&scene, fb_ref, NULL);
    scene.draw_scenery = 1;
    vrx_render_frame(&scene, fb, NULL);
    for (i = 0; i < FB_SIZE; i += 3) {
        sky += fb[i] == 135 && fb[i + 1] == 180 && fb[i + 2] == 225;
        barrier += (fb[i] == 205 && fb[i + 1] == 75) || fb[i] == 225;
        black += fb_ref[i] == 0 && fb_ref[i + 1] == 0 && fb_ref[i + 2] == 0;
    }
    VRX_CHECK(sky > 20000, "sky behind the scene");
    VRX_CHECK(barrier > 200, "barrier visible from the start line");
    VRX_CHECK(black > 20000, "draw_scenery = 0 keeps the black background");
}

/* D-S3-48: pieces level with the camera used to wrap around in the
 * library's int16 screen coordinates and cover the whole frame; and the
 * missing ground (D-S3-30) showed the sky. Checked all round the lap. */
VRX_TEST(scenery_never_floods_the_frame)
{
    const vrx_track_segment *seg;
    vrx_render_scene scene;
    int i, k, worst = 0, sky_low = 0;

    vrx_track_init(vrx_track_circuit_v1, VRX_TRACK_CIRCUIT_V1_COUNT);
    vrx_scenery_init();
    seg = vrx_track_segments();
    vrx_render_init(NULL);
    memset(&scene, 0, sizeof scene);
    scene.draw_ground = scene.draw_track = scene.camera_follow = 1;
    scene.draw_scenery = 1;
    for (k = 0; k < 256; k += 8) {
        int crown = 0;
        scene.car_position[0] = seg[k].center[0];
        scene.car_position[1] = VRX_PHYS_CG_HEIGHT;
        scene.car_position[2] = seg[k].center[2];
        scene.car_yaw = (fx_turn)fx_atan2(seg[k].tangent[0],
                                          seg[k].tangent[2]);
        vrx_render_frame(&scene, fb, NULL);
        for (i = 0; i < FB_SIZE; i += 3) {
            crown += (fb[i] == 60 && fb[i + 1] == 135) ||
                     (fb[i] == 55 && fb[i + 1] == 110);
            /* bottom half: road, ground, car - never sky */
            sky_low += i >= FB_SIZE / 2 && fb[i + 2] == 225 && fb[i] == 135;
        }
        if (crown > worst) {
            worst = crown;
        }
    }
    VRX_CHECK(worst < 640 * 480 / 20, "trees stay small on screen");
    VRX_CHECK(sky_low == 0, "no sky showing through the ground");
}

VRX_TEST(memory_accounting_adds_up)
{
    vrx_render_memory m;
    vrx_render_memory_get(&m);
    VRX_CHECK(m.framebuffer == 640u * 480u * 3u, "framebuffer bytes");
    VRX_CHECK(m.z_buffer == 640u * 480u * 4u, "32-bit z-buffer bytes");
    VRX_CHECK(m.meshes > 0 && m.world > 0, "meshes and world counted");
    VRX_CHECK(m.total == m.framebuffer + m.z_buffer + m.meshes + m.world,
              "total is the sum");
    /* Budget alarm: raise it deliberately, not by accident. */
    VRX_CHECK(m.total < 3u * 1024u * 1024u, "render path below 3 MB");
    vrx_render_memory_get(NULL);
}

const vrx_test_case vrx_debug_tests[] = {
    { "telemetry_does_not_change_the_step", telemetry_does_not_change_the_step },
    { "telemetry_values_are_physical", telemetry_values_are_physical },
    { "overlay_clips_and_scales", overlay_clips_and_scales },
    { "debug_view_draws_inside_its_panel", debug_view_draws_inside_its_panel },
    { "scenery_stays_outside_the_boundary", scenery_stays_outside_the_boundary },
    { "scenery_drops_pieces_on_a_tight_track", scenery_drops_pieces_on_a_tight_track },
    { "scenery_renders_only_when_asked", scenery_renders_only_when_asked },
    { "scenery_never_floods_the_frame", scenery_never_floods_the_frame },
    { "memory_accounting_adds_up", memory_accounting_adds_up }
};

const int vrx_debug_count =
    (int)(sizeof vrx_debug_tests / sizeof vrx_debug_tests[0]);
