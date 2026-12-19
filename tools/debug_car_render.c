
/* Probe (2026-12-19, car wheel visuals, D-S3-25..29): renders several
 * views of the car mesh to PPM files for visual inspection (wheels,
 * steering, suspension response, wheel spin, follow camera) plus
 * ground-only views used to isolate the ground-quad near-plane artifact
 * (D-S3-30). Not part of the build or the test suite; kept as a probe
 * precedent next to tools/debug_wheel.c. Compile manually against the
 * vrx_core/vrx_render objects (see git history for the command). */
#include <stdio.h>
#include <string.h>
#include "graphics/vrx_render.h"
#include "math/fx32.h"
#include "physics/vrx_physics.h"

static uint8_t fb[VRX_RENDER_WIDTH * VRX_RENDER_HEIGHT *
                 VRX_RENDER_BYTES_PER_PIXEL];

static void write_ppm(const char *name)
{
    FILE *f = fopen(name, "wb");
    int i;
    fprintf(f, "P6\n%d %d\n255\n", VRX_RENDER_WIDTH, VRX_RENDER_HEIGHT);
    for (i = 0; i < VRX_RENDER_WIDTH * VRX_RENDER_HEIGHT; i++) {
        fputc(fb[i * 3 + 0], f);
        fputc(fb[i * 3 + 1], f);
        fputc(fb[i * 3 + 2], f);
    }
    fclose(f);
}

static vrx_render_scene base_scene(void)
{
    vrx_render_scene s;
    int i;
    memset(&s, 0, sizeof s);
    s.draw_ground = 1;
    s.camera_follow = 0;
    s.car_position[1] = VRX_PHYS_CG_HEIGHT;
    for (i = 0; i < 4; i++) {
        s.wheel_suspension[i] = (fx32)16384; /* 0.25 m static */
    }
    return s;
}

int main(void)
{
    vrx_render_scene scene = base_scene();

    vrx_render_init(NULL);

    /* View 1: straight behind, static pose. */
    scene.camera_position[0] = 0;
    scene.camera_position[1] = fx32_from_int(2);
    scene.camera_position[2] = fx32_from_int(-8);
    scene.camera_yaw = 0;
    scene.camera_pitch = 0;
    vrx_render_frame(&scene, fb, NULL);
    write_ppm("build/car_rear.ppm");

    /* View 2: rear-left 3/4, steered +60 deg, wheels spinning (sim tick
     * advanced), front suspension compressed / rear drooped to show the
     * travel. */
    scene.camera_position[0] = fx32_from_int(-5);
    scene.camera_position[1] = fx32_from_int(3);
    scene.camera_position[2] = fx32_from_int(-7);
    scene.camera_yaw = (fx_turn)(0.62 * 65536 / 6.2831853f + 0.5f);
    scene.camera_pitch = -(fx_turn)(0.30 * 65536 / 6.2831853f + 0.5f);
    scene.car_steer = (fx32)(16384); /* +90 deg-ish: 0.25 turns */
    scene.wheel_speed[0] = fx32_from_float(8.0f);
    scene.wheel_speed[1] = fx32_from_float(8.0f);
    scene.wheel_speed[2] = fx32_from_float(8.0f);
    scene.wheel_speed[3] = fx32_from_float(8.0f);
    scene.sim_tick = 30;
    scene.wheel_suspension[0] = fx32_from_float(0.15f);
    scene.wheel_suspension[1] = fx32_from_float(0.35f);
    scene.wheel_suspension[2] = fx32_from_float(0.15f);
    scene.wheel_suspension[3] = fx32_from_float(0.35f);
    vrx_render_frame(&scene, fb, NULL);
    write_ppm("build/car_3q.ppm");


    /* View 3+4: ground only - car parked 200 m behind both cameras so
     * it is culled; isolates any ground/clipping artifact. */
    {
        vrx_render_scene g = base_scene();
        g.car_position[2] = fx32_from_int(-200); /* behind: culled */
        g.camera_position[0] = 0; g.camera_position[1] = fx32_from_int(2);
        g.camera_position[2] = fx32_from_int(-8); /* same as view 1 */
        vrx_render_frame(&g, fb, NULL);
        write_ppm("build/car_groundonly_rear.ppm");
        g.camera_position[0] = fx32_from_int(-5);
        g.camera_position[1] = fx32_from_int(3);
        g.camera_position[2] = fx32_from_int(-7);
        g.camera_yaw = (fx_turn)(0.62 * 65536 / 6.2831853f + 0.5f);
        g.camera_pitch = -(fx_turn)(0.30 * 65536 / 6.2831853f + 0.5f);
        vrx_render_frame(&g, fb, NULL);
        write_ppm("build/car_groundonly_3q.ppm");
    }

    /* View 5: follow camera (the in-game view) with the car. */
    {
        vrx_render_scene f = base_scene();
        f.camera_follow = 1;
        f.car_steer = (fx32)(8192);
        f.wheel_speed[0] = fx32_from_float(8.0f);
        f.wheel_speed[1] = fx32_from_float(8.0f);
        f.wheel_speed[2] = fx32_from_float(8.0f);
        f.wheel_speed[3] = fx32_from_float(8.0f);
        f.sim_tick = 30;
        vrx_render_frame(&f, fb, NULL);
        write_ppm("build/car_follow.ppm");
    }

    printf("wrote extra views\n");
    return 0;
}
