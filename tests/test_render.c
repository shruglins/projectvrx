#include "test_harness.h"

#include <string.h>

#include "graphics/vrx_car_models.h"
#include "graphics/vrx_palette.h"
#include "graphics/vrx_render.h"
#include "math/fx32.h"
#include "physics/vrx_physics.h"
#include "world/track_circuit_v1.h"
#include "world/vrx_track.h"

/* S3a renderer foundation tests (suite 10, D-S3-1..3): headless smoke
 * tests for the portable small3dlib core - counting pixel function via
 * the public framebuffer interface. No SDL, no window: runs on every
 * platform (D-S3-3), including the Saturn-target CI path.
 *
 * Pixel colors are the core's flat-shading constants (spec section 10
 * baseline): car body/nose = (200, 0, 0) red, ground = (0, 90, 0) green;
 * since D-S3-27 the car parts are coloured per triangle range: tyres
 * (40, 40, 45). */

static uint8_t fb[VRX_RENDER_WIDTH * VRX_RENDER_HEIGHT * VRX_RENDER_BYTES_PER_PIXEL];
/* Reference copy of a frame (difference checks in the wheel tests). */
static uint8_t fb_ref[VRX_RENDER_WIDTH * VRX_RENDER_HEIGHT *
                      VRX_RENDER_BYTES_PER_PIXEL];

/* Deterministic clock: +10 us per call, so stage timings are exact
 * (five now_us_or_zero calls per frame => 10 us per stage). Unit changed
 * from ms on 2026-12-19 (D-S3-45); the expected counts did not change. */
static int64_t fake_clock(void)
{
    static int64_t us;
    us += 10;
    return us;
}

static vrx_render_scene base_scene(void)
{
    vrx_render_scene s;
    int i;
    memset(&s, 0, sizeof s);
    s.draw_ground = 1;
    s.camera_follow = 1;
    /* D-S3-26: the car mesh is CoM-origin - place the car at the static
     * ride height with static suspension lengths (0.25 m: the tyre
     * bottoms land exactly on the ground plane) so it sits like the sim
     * does. steer/speed stay zero (defensive inputs, not a sim
     * snapshot); sim_tick 0 = fresh spin state. */
    s.car_position[1] = VRX_PHYS_CG_HEIGHT;
    for (i = 0; i < 4; i++) {
        s.wheel_suspension[i] = (fx32)16384; /* 0.25 m */
    }
    return s;
}

/* Fixed camera at (0, 2, -8) m looking +Z (toward the origin): used by
 * the sign/cull tests where the camera must NOT follow the car. */
static void fixed_cam_at_origin(vrx_render_scene *s)
{
    s->camera_follow = 0;
    s->camera_position[0] = fx32_from_int(0);
    s->camera_position[1] = fx32_from_int(2);
    s->camera_position[2] = fx32_from_int(-8);
    s->camera_yaw = 0;   /* look +Z */
    s->camera_pitch = 0;
}

/* From the left side, looking at the car: since D-CAR-8 the lower body is
 * as wide as the upper one, so from behind only 5 cm of each wheel shows. */
static void side_cam(vrx_render_scene *s)
{
    s->camera_follow = 0;
    s->camera_position[0] = fx32_from_int(-6);
    s->camera_position[1] = fx32_from_int(1);
    s->camera_position[2] = 0;
    s->camera_look_at = 1;
    s->camera_target[0] = 0;
    s->camera_target[1] = VRX_PHYS_CG_HEIGHT;
    s->camera_target[2] = 0;
}

static int count_color(uint8_t r_lo, uint8_t g_lo, uint8_t b_lo,
                       uint8_t r_hi, uint8_t g_hi, uint8_t b_hi)
{
    int n = 0;
    size_t i;
    for (i = 0; i < sizeof fb; i += VRX_RENDER_BYTES_PER_PIXEL) {
        if (fb[i + 0] >= r_lo && fb[i + 0] <= r_hi &&
            fb[i + 1] >= g_lo && fb[i + 1] <= g_hi &&
            fb[i + 2] >= b_lo && fb[i + 2] <= b_hi) {
            n++;
        }
    }
    return n;
}

static int count_car(void)
{
    return count_color(150, 0, 0, 255, 50, 50); /* red-dominant */
}

static int count_ground(void)
{
    return count_color(0, 60, 0, 50, 150, 50); /* green-dominant */
}

/* D-S3-27 part band: tyre (40,40,45). The band stays disjoint from
 * car-red, ground-green and the track palette (the closest entry, wet
 * asphalt (55,55,62), misses it on r and b). */
static int count_tires(void)
{
    return count_color(35, 35, 40, 50, 50, 55);
}

/* Mean x of the car pixels (centroid approximation for sign checks). */
static int car_centroid_x(void)
{
    long sum = 0;
    int n = 0;
    size_t i, px;
    for (i = 0; i < sizeof fb; i += VRX_RENDER_BYTES_PER_PIXEL) {
        if (fb[i + 0] >= 150 && fb[i + 0] <= 255 &&
            fb[i + 1] <= 50 && fb[i + 2] <= 50) {
            px = (i / VRX_RENDER_BYTES_PER_PIXEL) % VRX_RENDER_WIDTH;
            sum += (long)px;
            n++;
        }
    }
    return n > 0 ? (int)(sum / n) : -1;
}

VRX_TEST(render_follow_camera_smoke)
{
    vrx_render_scene scene = base_scene();
    memset(fb, 0, sizeof fb);
    vrx_render_init(fake_clock);
    vrx_render_frame(&scene, fb, NULL);

    /* The car must rasterize (follow camera looks straight at it). */
    VRX_CHECK(count_car() > 500, "car rasterizes with follow camera");
    /* The ground quad fills most of the frame (probe finding: the large
     * quad only renders with S3L_NEAR_CROSS_STRATEGY 2). */
    VRX_CHECK(count_ground() > 10000, "ground quad rasterizes");
    /* lookAt centers the car: centroid within +/- 60 px of screen center
     * (probe measured ~2% residual offset). */
    {
        int cx = car_centroid_x();
        VRX_CHECK(cx >= 260 && cx <= 380, "car centroid near screen center");
    }
}

/* Right-half vs left-half car pixel counts (screen split at x=320). */
static void count_car_halves(int *left, int *right)
{
    int i, x;
    *left = 0;
    *right = 0;
    for (i = 0; i < VRX_RENDER_HEIGHT; i++) {
        for (x = 0; x < VRX_RENDER_WIDTH; x++) {
            size_t off = ((size_t)i * VRX_RENDER_WIDTH + x) * VRX_RENDER_BYTES_PER_PIXEL;
            if (fb[off + 0] >= 150 && fb[off + 0] <= 255 &&
                fb[off + 1] <= 50 && fb[off + 2] <= 50) {
                if (x >= VRX_RENDER_WIDTH / 2) {
                    (*right)++;
                } else {
                    (*left)++;
                }
            }
        }
    }
}

/* Glass pixels (the cabin) left and right of the screen centre. */
static void count_glass_halves(int *left, int *right)
{
    int i;
    *left = 0;
    *right = 0;
    for (i = 0; i < VRX_RENDER_WIDTH * VRX_RENDER_HEIGHT; i++) {
        if (memcmp(&fb[(size_t)i * VRX_RENDER_BYTES_PER_PIXEL],
                   vrx_palette[VRX_COLOR_GLASS],
                   VRX_RENDER_BYTES_PER_PIXEL) == 0) {
            if (i % VRX_RENDER_WIDTH >= VRX_RENDER_WIDTH / 2) {
                (*right)++;
            } else {
                (*left)++;
            }
        }
    }
}

VRX_TEST(render_yaw_sign_right)
{
    /* Engine +yaw = right (nose toward +X). The core sign-flips yaw for
     * small3dlib (verified empirically); this test pins the mapping:
     * +90 deg must push the nose to the screen RIGHT half. */
    vrx_render_scene scene = base_scene();
    fixed_cam_at_origin(&scene);
    int right0, left0;

    /* yaw = 0: car centered and symmetric -> halves balanced. */
    scene.car_yaw = 0;
    memset(fb, 0, sizeof fb);
    vrx_render_init(fake_clock);
    vrx_render_frame(&scene, fb, NULL);
    count_car_halves(&left0, &right0);
    VRX_CHECK(count_car() > 500, "car visible with fixed camera");
    VRX_CHECK(left0 > 0 && right0 > 0, "car spans both halves at yaw=0");
    VRX_CHECK(left0 - right0 < 200 && right0 - left0 < 200,
              "car symmetric at yaw=0 (|L-R| < 200 px)");

    /* yaw = +90 deg (turn units: 65536/4): nose toward +X = screen right.
     * The default model (BMW 323Ci, 2026-12-20) has its cabin behind the
     * centre of mass, so the glass goes to the LEFT; at -90 deg to the
     * right (measured 1308 / 455 pixels). */
    scene.car_yaw = (fx_turn)(65536 / 4);
    memset(fb, 0, sizeof fb);
    vrx_render_frame(&scene, fb, NULL);
    {
        int left, right;
        count_glass_halves(&left, &right);
        VRX_CHECK(left > right + 400,
                  "+yaw puts the nose on screen right (sign flip correct)");
        scene.car_yaw = (fx_turn)(-65536 / 4);
        memset(fb, 0, sizeof fb);
        vrx_render_frame(&scene, fb, NULL);
        count_glass_halves(&left, &right);
        VRX_CHECK(right > left + 400, "-yaw puts the nose on screen left");
    }
}

VRX_TEST(render_cull_behind_camera)
{
    vrx_render_scene scene = base_scene();
    fixed_cam_at_origin(&scene);

    /* Car 20 m AHEAD of the fixed camera: visible. */
    scene.car_position[2] = fx32_from_int(20);
    memset(fb, 0, sizeof fb);
    vrx_render_init(fake_clock);
    vrx_render_frame(&scene, fb, NULL);
    VRX_CHECK(count_car() > 100, "car ahead of camera is visible");

    /* Car 12 m BEHIND the camera (camera looks +Z from z=-8): culled by
     * the model-level cull stage; ground still renders. */
    scene.car_position[2] = fx32_from_int(-20);
    memset(fb, 0, sizeof fb);
    vrx_render_frame(&scene, fb, NULL);
    VRX_CHECK(count_car() == 0, "car behind camera is culled");
    VRX_CHECK(count_ground() > 0, "ground still renders when car is culled");
}

VRX_TEST(render_ground_toggle)
{
    vrx_render_scene scene = base_scene();
    memset(fb, 0, sizeof fb);
    vrx_render_init(fake_clock);

    scene.draw_ground = 0;
    vrx_render_frame(&scene, fb, NULL);
    VRX_CHECK(count_ground() == 0, "draw_ground=0 removes the ground");
    VRX_CHECK(count_car() > 0, "car still renders without ground");

    scene.draw_ground = 1;
    memset(fb, 0, sizeof fb);
    vrx_render_frame(&scene, fb, NULL);
    VRX_CHECK(count_ground() > 0, "draw_ground=1 restores the ground");
}

VRX_TEST(render_timings_exact)
{
    vrx_render_scene scene = base_scene();
    vrx_render_timings timings;
    memset(&timings, 0xFF, sizeof timings); /* poison: must be overwritten */
    memset(fb, 0, sizeof fb);
    vrx_render_init(fake_clock);
    vrx_render_frame(&scene, fb, &timings);

    /* fake_clock advances 10 us per call; the five stage timestamps
     * bracket exactly one 10 us span per stage. */
    VRX_CHECK(timings.collect_us == 10, "collect stage timing");
    VRX_CHECK(timings.cull_us == 10, "cull stage timing");
    VRX_CHECK(timings.rasterize_us == 10, "rasterize stage timing");
    VRX_CHECK(timings.present_us == 10, "present stage timing");
}

VRX_TEST(render_resize_is_noop_and_null_clock)
{
    vrx_render_scene scene = base_scene();
    vrx_render_timings timings;
    memset(&timings, 0xFF, sizeof timings);
    memset(fb, 0, sizeof fb);

    /* D-S3-4: resize is part of the interface (D-S3-3) but the S3a core
     * keeps the fixed 640x480 grid - any request is accepted, grid stays. */
    vrx_render_init(fake_clock);
    vrx_render_resize(1280, 720);
    vrx_render_frame(&scene, fb, NULL);
    VRX_CHECK(count_car() > 0, "frame renders after resize request (fixed grid)");

    /* NULL clock disables timing: the timings struct is zeroed. */
    vrx_render_init(NULL);
    vrx_render_frame(&scene, fb, &timings);
    VRX_CHECK(timings.collect_us == 0 && timings.cull_us == 0 &&
              timings.rasterize_us == 0 && timings.present_us == 0,
              "NULL clock zeroes the timings");
}

/* S3b-3 (D-S3-18): track road mesh through the scene interface. The
 * render core reads the v1 track singleton; the car is placed on the
 * provisional circuit's segment 0 so the follow camera sees road. The
 * track palette (render core, D-S3-18) is matched exactly - the entries
 * are chosen to stay outside the car-red/ground-green bands above. */
static const uint8_t track_pal[VRX_SURFACE_COUNT][3] = {
    { 90,  90,  90 }, /* dry asphalt */
    { 55,  55,  62 }, /* wet asphalt */
    { 70, 120,  55 }, /* grass */
    {140, 115,  70 }, /* gravel */
    {190,  70,  60 }, /* kerbs */
    {150, 110,  75 }, /* dirt (S5-8, VRX_COLOR_DIRT) */
    { 85,  62,  42 }  /* mud (Sidewinder, VRX_COLOR_MUD) */
};

static int count_track(void)
{
    int n = 0;
    size_t i;
    int s;
    for (i = 0; i < sizeof fb; i += VRX_RENDER_BYTES_PER_PIXEL) {
        for (s = 0; s < VRX_SURFACE_COUNT; s++) {
            if (fb[i + 0] == track_pal[s][0] && fb[i + 1] == track_pal[s][1] &&
                fb[i + 2] == track_pal[s][2]) {
                n++;
                break;
            }
        }
    }
    return n;
}

VRX_TEST(render_track_mesh)
{
    vrx_render_scene scene = base_scene();
    uint16_t n = vrx_track_init(vrx_track_circuit_v1,
                                VRX_TRACK_CIRCUIT_V1_COUNT);
    const vrx_track_segment *segs = vrx_track_segments();

    VRX_CHECK(n == 256 && segs != NULL, "Prototype 01 circuit for the mesh test");

    /* Car on segment 0's center, nose along the circuit (+Z exactly -
     * the start straight, D-S3-23). D-S3-26: the mesh is CoM-origin, so
     * the car sits at center + static ride height. Follow camera 8 m
     * behind / 3 m up: the road fills the lower frame. */
    scene.car_position[0] = segs[0].center[0];
    scene.car_position[1] = fx32_add(segs[0].center[1], VRX_PHYS_CG_HEIGHT);
    scene.car_position[2] = segs[0].center[2];
    scene.car_yaw = 0;

    scene.draw_track = 1;
    memset(fb, 0, sizeof fb);
    vrx_render_init(fake_clock);
    vrx_render_frame(&scene, fb, NULL);
    VRX_CHECK(count_track() > 500, "track road mesh rasterizes");
    VRX_CHECK(count_car() > 0, "car still renders with the track on");

    /* Toggle: draw_track = 0 removes every track pixel. */
    scene.draw_track = 0;
    memset(fb, 0, sizeof fb);
    vrx_render_frame(&scene, fb, NULL);
    VRX_CHECK(count_track() == 0, "draw_track=0 removes the track");
}

/* --- Car physical elements (owner task 2026-12-19, D-S3-26..29) ------ */

VRX_TEST(render_car_wheels_visible)
{
    vrx_render_scene scene = base_scene();
    fixed_cam_at_origin(&scene);
    side_cam(&scene);
    memset(fb, 0, sizeof fb);
    vrx_render_init(fake_clock);
    vrx_render_frame(&scene, fb, NULL);
    VRX_CHECK(count_car() > 500, "body still renders red");
    VRX_CHECK(count_tires() > 100, "four wheels rasterize (tyre band)");
}

VRX_TEST(render_steering_visible)
{
    vrx_render_scene scene = base_scene();
    fixed_cam_at_origin(&scene);
    /* From the left side: since 2026-12-20 the body covers the front
     * wheels seen from behind. */
    scene.camera_position[0] = fx32_from_int(-6);
    scene.camera_position[1] = fx32_from_int(1);
    scene.camera_position[2] = 0;
    scene.camera_look_at = 1;
    scene.camera_target[0] = 0;
    scene.camera_target[1] = VRX_PHYS_CG_HEIGHT;
    scene.camera_target[2] = 0;

    scene.car_steer = VRX_ZERO;
    memset(fb, 0, sizeof fb);
    vrx_render_init(fake_clock);
    vrx_render_frame(&scene, fb, NULL);
    memcpy(fb_ref, fb, sizeof fb);

    /* +90 deg steer (turn units 65536/4): the front wheels rotate about
     * the body up axis through the mount, + = right (wheel nose toward
     * +X - the same mapping fx_mat3_rot_y(+a) uses, D-S3-28). */
    scene.car_steer = (fx32)(65536 / 4);
    memset(fb, 0, sizeof fb);
    vrx_render_frame(&scene, fb, NULL);
    VRX_CHECK(memcmp(fb, fb_ref, sizeof fb) != 0, "steering changes the framebuffer");
    VRX_CHECK(count_tires() > 100, "wheels still visible while steering");
}

VRX_TEST(render_suspension_response)
{
    vrx_render_scene scene = base_scene();
    fixed_cam_at_origin(&scene);
    side_cam(&scene);
    int i;

    /* Full bump (clamped to SUS_MIN by the render core) vs full droop:
     * the strut length and the wheel height must change the frame. */
    for (i = 0; i < 4; i++) {
        scene.wheel_suspension[i] = fx32_from_float(0.10f);
    }
    memset(fb, 0, sizeof fb);
    vrx_render_init(fake_clock);
    vrx_render_frame(&scene, fb, NULL);
    memcpy(fb_ref, fb, sizeof fb);

    for (i = 0; i < 4; i++) {
        scene.wheel_suspension[i] = fx32_from_float(0.40f);
    }
    memset(fb, 0, sizeof fb);
    vrx_render_frame(&scene, fb, NULL);
    VRX_CHECK(memcmp(fb, fb_ref, sizeof fb) != 0, "suspension length changes the frame");
    VRX_CHECK(count_tires() > 50, "wheels visible at full droop too");
    VRX_CHECK(count_car() > 500, "body unaffected by the suspension input");
}

VRX_TEST(render_wheel_spin_advances)
{
    vrx_render_scene scene = base_scene();
    fixed_cam_at_origin(&scene);
    side_cam(&scene);
    int i;

    vrx_render_init(fake_clock);

    /* tick 0, no wheel speed: reference frame (fresh spin state). */
    scene.sim_tick = 0;
    memset(fb, 0, sizeof fb);
    vrx_render_frame(&scene, fb, NULL);
    memcpy(fb_ref, fb, sizeof fb);

    /* Determinism: the same tick again integrates dt = 0 -> the frame
     * must be bit-identical. */
    memset(fb, 0, sizeof fb);
    vrx_render_frame(&scene, fb, NULL);
    VRX_CHECK(memcmp(fb, fb_ref, sizeof fb) == 0, "same tick -> identical frame");

    /* One second later at 10 m/s: 10/0.3 * 1 s ~ 109.8 deg of roll -
     * not a multiple of the 60 deg hex symmetry, so the wheels must
     * look different. */
    scene.sim_tick = 60;
    for (i = 0; i < 4; i++) {
        scene.wheel_speed[i] = fx32_from_float(10.0f);
    }
    memset(fb, 0, sizeof fb);
    vrx_render_frame(&scene, fb, NULL);
    VRX_CHECK(memcmp(fb, fb_ref, sizeof fb) != 0, "wheel spin changes the frame");

    /* Tick regression (sim reset) restarts the phases: back to the
     * reference orientation, bit-identical. */
    scene.sim_tick = 0;
    memset(fb, 0, sizeof fb);
    vrx_render_frame(&scene, fb, NULL);
    VRX_CHECK(memcmp(fb, fb_ref, sizeof fb) == 0, "tick regression resets the spin");
}

/* The dune buggy (buggy-4, D-BUG-20): its wheels stand free, so from
 * behind far more tyre shows than on a saloon, and they follow the
 * buggy's own suspension. */
VRX_TEST(render_buggy_wheels)
{
    vrx_render_scene scene = base_scene();
    int saloon_tyres, buggy_tyres, buggy_body, w;

    fixed_cam_at_origin(&scene);
    vrx_render_init(fake_clock);
    memset(fb, 0, sizeof fb);
    vrx_render_frame(&scene, fb, NULL);
    saloon_tyres = count_tires();

    scene.car_model = VRX_CAR_BUGGY;
    scene.car_position[1] = vrx_car_model_get(VRX_CAR_BUGGY)->cg_height;
    for (w = 0; w < 4; w++) {
        vrx_car_wheel_geom g;

        vrx_car_model_wheel(VRX_CAR_BUGGY, w, &g);
        scene.wheel_suspension[w] = g.sus_static;
    }
    memset(fb, 0, sizeof fb);
    vrx_render_frame(&scene, fb, NULL);
    buggy_tyres = count_tires();
    buggy_body = count_car();
    memcpy(fb_ref, fb, sizeof fb);
    printf("    tyre pixels from behind: saloon %d, buggy %d; buggy body %d\n",
           saloon_tyres, buggy_tyres, buggy_body);
    VRX_CHECK(buggy_body > 500, "buggy body renders red");
    VRX_CHECK(buggy_tyres > 2 * saloon_tyres + 200,
              "buggy wheels show from behind");

    for (w = 0; w < 4; w++) {
        scene.wheel_suspension[w] = fx32_from_float(0.30f);
    }
    memset(fb, 0, sizeof fb);
    vrx_render_frame(&scene, fb, NULL);
    VRX_CHECK(memcmp(fb, fb_ref, sizeof fb) != 0,
              "buggy suspension moves its wheels");
}


const vrx_test_case vrx_render_tests[] = {
    { "render_follow_camera_smoke", render_follow_camera_smoke },
    { "render_yaw_sign_right", render_yaw_sign_right },
    { "render_cull_behind_camera", render_cull_behind_camera },
    { "render_ground_toggle", render_ground_toggle },
    { "render_timings_exact", render_timings_exact },
    { "render_resize_is_noop_and_null_clock", render_resize_is_noop_and_null_clock },
    { "render_track_mesh", render_track_mesh },
    { "render_car_wheels_visible", render_car_wheels_visible },
    { "render_steering_visible", render_steering_visible },
    { "render_suspension_response", render_suspension_response },
    { "render_wheel_spin_advances", render_wheel_spin_advances },
    { "render_buggy_wheels", render_buggy_wheels }
};

const int vrx_render_count =
    (int)(sizeof(vrx_render_tests) / sizeof(vrx_render_tests[0]));