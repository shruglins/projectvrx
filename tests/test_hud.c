#include "test_harness.h"

#include <math.h>
#include <string.h>

#include "core/vrx_sim.h"
#include "graphics/vrx_camera.h"
#include "graphics/vrx_camera_fx.h"
#include "physics/vrx_car_params.h"
#include <stdio.h>
#include "graphics/vrx_hud.h"
#include "graphics/vrx_hud_panel.h"
#include "graphics/vrx_overlay.h"
#include "world/track_circuit_v1.h"
#include "world/vrx_track.h"

/* Overlay, HUD and chase camera tests (suite 14, S3c, D-S3-33/37/38/41). */

#define FB_SIZE (VRX_RENDER_WIDTH * VRX_RENDER_HEIGHT * \
                 VRX_RENDER_BYTES_PER_PIXEL)
#define GUARD 4096

/* Guard bytes around the framebuffer catch out-of-bounds writes. */
static uint8_t guarded[GUARD + FB_SIZE + GUARD];
static uint8_t *const fb = guarded + GUARD;
static uint8_t fb_ref[FB_SIZE];
static const vrx_rgb white = { 255, 255, 255 };

static void clear_fb(void)
{
    memset(guarded, 0xA5, sizeof guarded);
    memset(fb, 0, FB_SIZE);
}

static int guards_intact(void)
{
    int i;
    for (i = 0; i < GUARD; i++) {
        if (guarded[i] != 0xA5 || guarded[GUARD + FB_SIZE + i] != 0xA5) {
            return 0;
        }
    }
    return 1;
}

static int lit(int x, int y)
{
    const uint8_t *p = &fb[(y * VRX_RENDER_WIDTH + x) *
                           VRX_RENDER_BYTES_PER_PIXEL];
    return p[0] || p[1] || p[2];
}

static int count_lit(int x0, int y0, int x1, int y1)
{
    int x, y, n = 0;
    for (y = y0; y < y1; y++) {
        for (x = x0; x < x1; x++) {
            n += lit(x, y);
        }
    }
    return n;
}

static int count_all(void)
{
    return count_lit(0, 0, VRX_RENDER_WIDTH, VRX_RENDER_HEIGHT);
}

VRX_TEST(overlay_glyph_pixels)
{
    static const char *const one[7] = { /* the '1' glyph */
        "..#..", ".##..", "..#..", "..#..", "..#..", "..#..", ".###."
    };
    int x, y, ok = 1;

    clear_fb();
    vrx_overlay_text(fb, 10, 20, 1, white, "1");
    for (y = 0; y < 7; y++) {
        for (x = 0; x < 5; x++) {
            ok &= lit(10 + x, 20 + y) == (one[y][x] == '#');
        }
    }
    VRX_CHECK(ok, "glyph '1' matches pixel for pixel");
    x = count_all();
    clear_fb();
    vrx_overlay_text(fb, 10, 20, 3, white, "1");
    VRX_CHECK(count_all() == 9 * x, "scale 3 covers nine times the pixels");
}

VRX_TEST(overlay_width_and_case)
{
    VRX_CHECK(vrx_overlay_text_width("", 1) == 0, "empty text");
    VRX_CHECK(vrx_overlay_text_width("A", 1) == 5, "one glyph");
    VRX_CHECK(vrx_overlay_text_width("ABC", 2) == 34, "three glyphs, scale 2");

    clear_fb();
    vrx_overlay_text(fb, 0, 0, 1, white, "GEAR");
    memcpy(fb_ref, fb, FB_SIZE);
    clear_fb();
    vrx_overlay_text(fb, 0, 0, 1, white, "gear");
    VRX_CHECK(memcmp(fb, fb_ref, FB_SIZE) == 0, "lowercase = uppercase");
}

VRX_TEST(overlay_clipping)
{
    clear_fb();
    vrx_overlay_rect(fb, -10, -10, 20, 20, white);
    VRX_CHECK(count_all() == 100, "rect clipped at the top-left");
    clear_fb();
    vrx_overlay_rect(fb, VRX_RENDER_WIDTH - 5, VRX_RENDER_HEIGHT - 5, 99, 99,
                     white);
    VRX_CHECK(count_all() == 25, "rect clipped at the bottom-right");
    clear_fb();
    vrx_overlay_rect(fb, 700, 10, 10, 10, white);
    vrx_overlay_rect(fb, 10, 10, -5, 10, white);
    VRX_CHECK(count_all() == 0, "off-screen and negative sizes draw nothing");
    vrx_overlay_text(fb, -7, -3, 4, white, "WWW");
    vrx_overlay_text(fb, VRX_RENDER_WIDTH - 9, VRX_RENDER_HEIGHT - 9, 4, white,
                     "WWW");
    VRX_CHECK(count_all() > 0 && guards_intact(), "no write out of bounds");
}

VRX_TEST(hud_time_format)
{
    char t[32];
    vrx_hud_format_time(0, t, (int)sizeof t);
    VRX_CHECK(strcmp(t, "-:--.--") == 0, "no time yet");
    vrx_hud_format_time(60 * 83 + 30, t, (int)sizeof t);
    VRX_CHECK(strcmp(t, "1:23.50") == 0, "1:23.50");
    vrx_hud_format_time(1, t, (int)sizeof t);
    VRX_CHECK(strcmp(t, "0:00.01") == 0, "one tick truncates to 0.01");
}

VRX_TEST(hud_draws_in_its_bands)
{
    vrx_sim_state sim;
    vrx_lap_state lap;

    vrx_sim_reset(&sim);
    vrx_lap_init(&lap);
    clear_fb();
    vrx_hud_draw(fb, &sim, &lap);
    VRX_CHECK(count_lit(0, 0, 320, VRX_RENDER_HEIGHT) == 0 &&
              count_lit(320, VRX_HUD_RACE_BOTTOM, 640, VRX_HUD_TOP) == 0,
              "nothing on the left or in the middle");
    VRX_CHECK(count_lit(320, 0, 640, VRX_HUD_RACE_BOTTOM) > 1000 &&
              count_lit(320, VRX_HUD_TOP, 640, VRX_RENDER_HEIGHT) > 1000,
              "times and speed drawn");
    memcpy(fb_ref, fb, FB_SIZE);

    sim.vehicle.velocity[2] = fx32_from_int(30);
    clear_fb();
    vrx_hud_draw(fb, &sim, &lap);
    VRX_CHECK(memcmp(fb, fb_ref, FB_SIZE) != 0, "speed changes the HUD");
    memcpy(fb_ref, fb, FB_SIZE);

    /* Speed does not depend on the heading. */
    sim.vehicle.velocity[2] = VRX_ZERO;
    sim.vehicle.velocity[0] = fx32_from_int(-30);
    clear_fb();
    vrx_hud_draw(fb, &sim, &lap);
    VRX_CHECK(memcmp(fb, fb_ref, FB_SIZE) == 0, "same speed, any heading");

    /* Extreme values stay inside the buffer. */
    sim.vehicle.engine_rpm = INT32_MAX;
    sim.vehicle.velocity[0] = INT32_MAX;
    lap.laps_completed = 65535;
    lap.phase = VRX_LAP_RUNNING;
    lap.current_ticks = lap.last_ticks = lap.best_ticks = 0xFFFFFFFFu;
    clear_fb();
    vrx_hud_draw(fb, &sim, &lap);
    VRX_CHECK(guards_intact(), "extreme values never write out of bounds");
}

/* Only what changed is drawn: after any run of values the bands must be the
 * same as when the last values are drawn on empty ones, and every change must
 * have been reported (the Saturn copies just that). */
static vrx_hud_band g_hud_copy[VRX_HUD_BANDS], g_hud_fresh[VRX_HUD_BANDS];

static void hud_copy(int band, int word, int row, int words, int rows)
{
    int y;

    for (y = row; y < row + rows; y++) {
        memcpy(&g_hud_copy[band][y][word], &vrx_hud_bands[band][y][word],
               (size_t)words * sizeof(uint16_t));
    }
}

VRX_TEST(hud_panel_draws_changes)
{
    uint32_t seed = 1;
    int i, bad = 0, missed = 0;

    vrx_hud_panel_init(hud_copy);
    for (i = 0; i < 400; i++) {
        vrx_hud_values v = { 0 };
        vrx_hud_race r = { 0 };
        const vrx_hud_values *times;

        seed = seed * 1103515245u + 12345u;
        v.kmh = i < 200 ? i / 3 : (int)(seed >> 8 & 255);
        v.gear = (int)(seed >> 16 & 7) - 1;
        v.rpm = (int)(seed >> 12 & 8191);
        v.upshift = v.rpm >= 5500;
        v.lap_running = i > 5;
        v.current_ticks = i < 200 ? 590u + (uint32_t)i : seed >> 14;
        v.last_ticks = (uint32_t)(i / 50) * 777u;
        v.best_ticks = (uint32_t)(i / 90) * 555u;
        r.shown = i % 97 != 0;
        r.place = 1 + (int)(seed >> 20 & 1023) % 6;
        r.cars = 6;
        r.lap = 1 + i / 30;
        r.laps = 20;
        r.damage = i < 100 ? -1 : i / 4;
        times = i % 83 != 0 ? &v : NULL;
        vrx_hud_panel_drive(&v);
        vrx_hud_panel_times(times);
        vrx_hud_panel_race(&r);
        missed += memcmp(g_hud_copy, vrx_hud_bands, sizeof g_hud_copy) != 0;
        if (i % 7 == 0) {
            memcpy(g_hud_fresh, vrx_hud_bands, sizeof g_hud_fresh);
            vrx_hud_panel_init(hud_copy);
            vrx_hud_panel_drive(&v);
            vrx_hud_panel_times(times);
            vrx_hud_panel_race(&r);
            bad += memcmp(g_hud_fresh, vrx_hud_bands, sizeof g_hud_fresh) != 0;
        }
    }
    VRX_CHECK(missed == 0, "every change is reported");
    VRX_CHECK(bad == 0, "the same as drawn on empty bands");
    vrx_hud_panel_init(NULL);
}

/* --- Chase camera ---------------------------------------------------- */

static float gap_m(const vrx_render_scene *s, const vrx_sim_state *sim)
{
    float dx = fx32_to_float(sim->vehicle.position[0] - s->camera_position[0]);
    float dz = fx32_to_float(sim->vehicle.position[2] - s->camera_position[2]);
    return sqrtf(dx * dx + dz * dz);
}

VRX_TEST(camera_starts_behind_and_holds_between_ticks)
{
    vrx_chase_camera cam;
    vrx_sim_state sim;
    vrx_render_scene a, b;

    memset(&a, 0, sizeof a);
    vrx_chase_camera_reset(&cam);
    vrx_sim_reset(&sim);
    vrx_chase_camera_update(&cam, &sim, &a);
    VRX_CHECK(a.camera_position[2] < fx32_from_int(-4) &&
              a.camera_position[0] > -655 && a.camera_position[0] < 655,
              "directly behind the car");
    VRX_CHECK(a.camera_target[2] > VRX_ONE, "looks ahead of the car");

    sim.vehicle.rotation[0] = 8192;
    sim.tick = 5;
    vrx_chase_camera_update(&cam, &sim, &a);
    memcpy(&b, &a, sizeof a);
    vrx_chase_camera_update(&cam, &sim, &b);
    VRX_CHECK(memcmp(&a, &b, sizeof a) == 0, "same tick, same camera");
}

/* Mean screen column of the red car body, in pixels. */
static float red_centre_x(const uint8_t *fb)
{
    double sum = 0.0;
    int n = 0, i;
    for (i = 0; i < VRX_RENDER_WIDTH * VRX_RENDER_HEIGHT; i++) {
        const uint8_t *p = &fb[i * VRX_RENDER_BYTES_PER_PIXEL];
        if (p[0] == 200 && p[1] == 0 && p[2] == 0) {
            sum += i % VRX_RENDER_WIDTH;
            n++;
        }
    }
    return n > 0 ? (float)(sum / n) : -1.0f;
}

/* D-S3-49: a slowly turning view must move the picture a little every
 * frame. With the library's 0.70 degree steps it stood still for several
 * frames and then jumped about 4 px. */
VRX_TEST(camera_turns_without_steps)
{
    static uint8_t fb[VRX_RENDER_WIDTH * VRX_RENDER_HEIGHT *
                      VRX_RENDER_BYTES_PER_PIXEL];
    vrx_render_scene s;
    float first = 0.0f, prev = 0.0f, worst = 0.0f;
    int look_at, i;

    for (look_at = 0; look_at < 2; look_at++) {
        memset(&s, 0, sizeof s);
        s.camera_position[1] = fx32_from_int(2);
        s.camera_position[2] = fx32_from_int(-12);
        s.camera_look_at = look_at;
        s.camera_target[1] = fx32_from_int(2);
        vrx_render_init(NULL);
        for (i = 0; i <= 40; i++) {
            float x, step;
            /* 0.1 degree (about 0.56 px) per frame, both ways to aim. */
            s.camera_yaw = (fx_turn)(i * 18);
            s.camera_target[0] = (fx32)(i * 0.0017258f * 12.0f * 65536.0f);
            vrx_render_frame(&s, fb, NULL);
            x = red_centre_x(fb);
            step = prev - x;
            if (i == 0) {
                first = x;
                worst = 0.0f;
            } else if (fabsf(step - 0.553f) > worst) {
                worst = fabsf(step - 0.553f);
            }
            prev = x;
        }
        VRX_CHECK(first - prev > 20.0f && first - prev < 25.0f,
                  "the view turned by 4 degrees in total");
        VRX_CHECK(worst < 0.75f, "every frame moves by about the same");
    }
}

VRX_TEST(scene_blend_between_ticks)
{
    vrx_render_scene a, b, m;
    memset(&a, 0, sizeof a);
    memset(&b, 0, sizeof b);
    a.car_yaw = 65436; /* 100 units left of straight ahead */
    b.car_yaw = 300;
    b.car_position[0] = VRX_ONE;
    a.camera_target[2] = -VRX_ONE;
    b.camera_target[2] = VRX_ONE;
    b.sim_tick = 1;
    b.draw_track = 1;

    vrx_render_scene_lerp(&a, &b, 0.5f, &m);
    VRX_CHECK(m.car_yaw == 100, "angle takes the short way round");
    VRX_CHECK(m.car_position[0] == VRX_ONE / 2, "position half way");
    VRX_CHECK(m.camera_target[2] == 0, "camera half way");
    VRX_CHECK(m.sim_tick == 1 && m.draw_track == 1, "switches from b");

    vrx_render_scene_lerp(&a, &b, 0.0f, &m);
    VRX_CHECK(m.car_yaw == a.car_yaw && m.car_position[0] == 0, "t = 0");
    vrx_render_scene_lerp(&a, &b, 1.0f, &m);
    VRX_CHECK(memcmp(&m, &b, sizeof m) == 0, "t = 1");
}

VRX_TEST(camera_heading_settles_without_overshoot)
{
    vrx_chase_camera cam;
    vrx_sim_state sim;
    vrx_render_scene s;
    float max_heading = 0.0f;
    const float quarter = 1.5707963f;
    int i;

    memset(&s, 0, sizeof s);
    vrx_chase_camera_reset(&cam);
    vrx_sim_reset(&sim);
    vrx_chase_camera_update(&cam, &sim, &s);
    sim.vehicle.rotation[0] = 16384; /* +90 deg step */
    sim.tick++;
    vrx_chase_camera_update(&cam, &sim, &s);
    VRX_CHECK(cam.heading > 0.0f && cam.heading < 0.1f, "follows smoothly");
    for (i = 0; i < 180; i++) {
        sim.tick++;
        vrx_chase_camera_update(&cam, &sim, &s);
        if (cam.heading > max_heading) {
            max_heading = cam.heading;
        }
    }
    VRX_CHECK(fabsf(cam.heading - quarter) < 0.01f, "settles on the car yaw");
    VRX_CHECK(max_heading < quarter * 1.02f, "critically damped");

    /* Across the +-180 deg seam the camera takes the short way. */
    vrx_chase_camera_reset(&cam);
    sim.vehicle.rotation[0] = (fx_turn)(32768 - 500);
    vrx_chase_camera_update(&cam, &sim, &s);
    sim.vehicle.rotation[0] = (fx_turn)(32768 + 500);
    for (i = 0; i < 60; i++) {
        sim.tick++;
        vrx_chase_camera_update(&cam, &sim, &s);
        if (fabsf(cam.heading) < 3.0f) {
            break;
        }
    }
    VRX_CHECK(i == 60, "no spin through zero at the seam");
}

VRX_TEST(camera_snaps_on_reset_and_teleport)
{
    vrx_chase_camera cam;
    vrx_sim_state sim;
    vrx_render_scene s;

    memset(&s, 0, sizeof s);
    vrx_chase_camera_reset(&cam);
    vrx_sim_reset(&sim);
    sim.tick = 100;
    sim.vehicle.rotation[0] = 32768;
    vrx_chase_camera_update(&cam, &sim, &s);

    vrx_sim_reset(&sim); /* tick regresses */
    vrx_chase_camera_update(&cam, &sim, &s);
    VRX_CHECK(cam.heading == 0.0f && cam.heading_rate == 0.0f,
              "sim reset snaps");

    sim.tick = 1;
    sim.vehicle.position[0] = fx32_from_int(50);
    sim.vehicle.rotation[0] = 16384;
    vrx_chase_camera_update(&cam, &sim, &s);
    VRX_CHECK(fabsf(cam.heading - 1.5707963f) < 0.001f, "teleport snaps");
}

/* buggy-7 (D-BUG-7): a jump of 1.6 m (a hop of 0.8 s), the same height
 * curve flown (all wheels at full droop) and driven (wheels down): in the
 * air the camera rises less, both cameras alike, never 1 m below the car;
 * after the landing it is back to the normal follow within 0.5 s. */
static void jump_path(int air, float *peak, float *lag, float *fx_err,
                      int *calm_after)
{
    vrx_chase_camera cam;
    vrx_chase_camera_fx camfx;
    vrx_sim_state sim;
    vrx_render_scene s;
    fx32 base, droop = vrx_car_params_get(3)->sus_max;
    int t, w;

    memset(&s, 0, sizeof s);
    vrx_chase_camera_reset(&cam);
    vrx_chase_camera_fx_reset(&camfx);
    vrx_sim_reset_car(&sim, 3);
    base = sim.vehicle.position[1];
    *peak = 0.0f;
    *lag = 0.0f;
    *fx_err = 0.0f;
    for (t = 0; t <= 120; t++) {
        float h = 0.0f, ch;

        sim.tick = (uint32_t)t;
        if (t >= 10 && t < 58) {
            float x = (float)(t - 10) / 48.0f; /* 0..1 over 0.8 s */

            h = 6.4f * x * (1.0f - x);          /* peak 1.6 m */
        }
        sim.vehicle.position[1] = base + fx32_from_float(h);
        for (w = 0; w < 4; w++) {
            sim.vehicle.suspension_length[w] =
                air && h > 0.0f ? droop : droop - 0x2000;
        }
        vrx_chase_camera_update(&cam, &sim, &s);
        vrx_chase_camera_fx_update(&camfx, &sim, &s);
        ch = cam.height - fx32_to_float(base);
        *peak = ch > *peak ? ch : *peak;
        *lag = h - ch > *lag ? h - ch : *lag;
        if (fabsf(cam.height - fx32_to_float(camfx.height)) > *fx_err) {
            *fx_err = fabsf(cam.height - fx32_to_float(camfx.height));
        }
        if (t == 58 + 30) {
            *calm_after = cam.calm == 30 && camfx.calm == 30;
        }
    }
}

VRX_TEST(camera_eases_its_height_on_jumps)
{
    float peak_air, lag_air, err_air, peak_road, lag_road, err_road;
    int calm_air = 0, calm_road = 0;

    jump_path(1, &peak_air, &lag_air, &err_air, &calm_air);
    jump_path(0, &peak_road, &lag_road, &err_road, &calm_road);
    printf("    camera rise on a 1.6 m jump: %.2f m in the air, %.2f m on "
           "wheels; most lag %.2f m; fixed point within %.3f m\n",
           peak_air, peak_road, lag_air, err_air);
    VRX_CHECK(peak_air < peak_road - 0.2f, "rises less in the air");
    VRX_CHECK(lag_air <= 1.0f + 0.001f, "never 1 m below the car");
    VRX_CHECK(err_air < 0.02f && err_road < 0.02f,
              "the Saturn's camera the same");
    VRX_CHECK(calm_air && calm_road, "normal follow 0.5 s after landing");
}

VRX_TEST(camera_steady_at_speed)
{
    vrx_chase_camera cam;
    vrx_sim_state sim;
    vrx_render_scene s;
    vrx_sim_input in = { VRX_ONE, VRX_ZERO, VRX_ZERO };
    float g, prev, max_step = 0.0f;
    int i;

    memset(&s, 0, sizeof s);
    vrx_chase_camera_reset(&cam);
    vrx_sim_reset(&sim);
    vrx_chase_camera_update(&cam, &sim, &s);
    prev = gap_m(&s, &sim);
    for (i = 0; i < 600; i++) {
        if (i == 400) { /* full brake from speed */
            in.throttle = VRX_ZERO;
            in.brake = VRX_ONE;
        }
        vrx_sim_step(&sim, &in);
        vrx_chase_camera_update(&cam, &sim, &s);
        g = gap_m(&s, &sim);
        if (fabsf(g - prev) > max_step) {
            max_step = fabsf(g - prev);
        }
        prev = g;
        if (g < 4.3f || g > 5.6f) {
            break;
        }
    }
    VRX_CHECK(i == 600, "distance stays within 4.3..5.6 m");
    VRX_CHECK(max_step < 0.03f, "distance never jumps between ticks");
}

VRX_TEST(camera_frames_the_car)
{
    vrx_chase_camera cam;
    vrx_sim_state sim;
    vrx_render_scene s;
    long sum = 0;
    int x, y, n = 0;

    vrx_track_init(vrx_track_circuit_v1, VRX_TRACK_CIRCUIT_V1_COUNT);
    memset(&s, 0, sizeof s);
    vrx_chase_camera_reset(&cam);
    vrx_sim_reset(&sim);
    sim.vehicle.rotation[0] = 50000; /* arbitrary heading */
    s.car_position[1] = sim.vehicle.position[1];
    s.car_yaw = sim.vehicle.rotation[0];
    s.draw_ground = 1;
    s.draw_track = 1;
    vrx_chase_camera_update(&cam, &sim, &s);
    vrx_render_init(NULL);
    clear_fb();
    vrx_render_frame(&s, fb, NULL);
    for (y = 0; y < VRX_RENDER_HEIGHT; y++) {
        for (x = 0; x < VRX_RENDER_WIDTH; x++) {
            const uint8_t *p = &fb[(y * VRX_RENDER_WIDTH + x) * 3];
            if (p[0] == 200 && p[1] == 0 && p[2] == 0) {
                sum += x;
                n++;
            }
        }
    }
    VRX_CHECK(n > 500, "the look-at camera sees the car");
    VRX_CHECK(n > 0 && sum / n > 260 && sum / n < 380, "car centered");
}

/* The integer HUD numbers (S4-3) against the float formulas they replaced. */
VRX_TEST(hud_values_match_float)
{
    vrx_sim_state sim;
    vrx_lap_state lap;
    vrx_hud_values hud;
    int i, off = 0;

    vrx_sim_reset(&sim);
    vrx_lap_init(&lap);
    for (i = 0; i < 4000; i++) {
        float vx = (float)(i % 61) - 30.0f, vz = (float)i * 0.0173f;
        float kmh = sqrtf(vx * vx + vz * vz) * 3.6f;
        float rpm = 800.0f + (float)i * 1.37f;

        sim.vehicle.velocity[0] = fx32_from_float(vx);
        sim.vehicle.velocity[2] = fx32_from_float(vz);
        sim.vehicle.engine_rpm = fx32_from_float(rpm);
        vrx_hud_values_get(&hud, &sim, &lap);
        /* One unit may go the other way only right at a half. */
        off += fabsf((float)hud.kmh - kmh) > 0.51f;
        off += fabsf((float)hud.rpm - rpm) > 0.51f;
    }
    VRX_CHECK(off == 0, "speed and rpm are the rounded values");
    VRX_CHECK(hud.gear == 1 && hud.lap == 1 && !hud.lap_running,
              "first gear, first lap, clock not running");
}

const vrx_test_case vrx_hud_tests[] = {
    { "overlay: glyph pixels", overlay_glyph_pixels },
    { "overlay: width and case", overlay_width_and_case },
    { "overlay: clipping", overlay_clipping },
    { "hud: time format", hud_time_format },
    { "hud: draws in its bands", hud_draws_in_its_bands },
    { "hud: draws only what changed", hud_panel_draws_changes },
    { "camera: starts behind, holds between ticks",
      camera_starts_behind_and_holds_between_ticks },
    { "camera: turns without steps", camera_turns_without_steps },
    { "render: blends between ticks", scene_blend_between_ticks },
    { "camera: heading settles without overshoot",
      camera_heading_settles_without_overshoot },
    { "camera: snaps on reset and teleport", camera_snaps_on_reset_and_teleport },
    { "camera: eases its height on jumps", camera_eases_its_height_on_jumps },
    { "camera: steady at speed", camera_steady_at_speed },
    { "camera: frames the car", camera_frames_the_car },
    { "hud: integer values match the float formulas", hud_values_match_float },
};
const int vrx_hud_count = (int)(sizeof(vrx_hud_tests) /
                                sizeof(vrx_hud_tests[0]));
