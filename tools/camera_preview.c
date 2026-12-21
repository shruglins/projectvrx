/* Probe (2026-12-20, close chase camera, D-CAM-1..3): runs the real race
 * at full throttle for N ticks and writes the PC picture of the chase view,
 * HUD included, to a PPM file, with the positions of the cars and the
 * camera on stdout. Used to pick the camera values and for before/after
 * pictures. Not part of the build or the tests. Build it like vrx_tests,
 * against the vrx_core and vrx_render sources, for example on Linux:
 *   gcc -std=c99 -O2 -D_POSIX_C_SOURCE=200809L -Iengine
 *       -Ithird_party/small3dlib tools/camera_preview.c <core and render
 *       sources from CMakeLists.txt> -lm
 * Usage: camera_preview out.ppm [ticks=420] [circuit=0] [steer_milli=0]
 *        [marks=1] [camera=0]; camera 1 = top-down fixed, 2 = top-down
 *        turning with the car (D-TOP-1); steer "d" = the test driver (vrx_determinism_drive),
 *        marks 0 = no road marks (D-MARK-1), for before pictures. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ai/vrx_race.h"
#include "core/vrx_determinism.h"
#include "graphics/vrx_road_marks.h"
#include "graphics/vrx_camera.h"
#include "graphics/vrx_camera_top.h"
#include "graphics/vrx_car_models.h"
#include "graphics/vrx_hud.h"
#include "graphics/vrx_render.h"
#include "graphics/vrx_scene.h"
#include "world/vrx_circuits.h"

static uint8_t fb[VRX_RENDER_WIDTH * VRX_RENDER_HEIGHT * 3];
static vrx_race race;
static vrx_render_scene opp[VRX_RACE_MAX_OPPONENTS];

int main(int argc, char **argv)
{
    int ticks = argc > 2 ? atoi(argv[2]) : 420;
    int circuit = argc > 3 ? atoi(argv[3]) : 0;
    float steer = argc > 4 ? (float)atoi(argv[4]) / 1000.0f : 0.0f;
    int drive = argc > 4 && argv[4][0] == 'd';
    int marks = argc > 5 ? atoi(argv[5]) : 1;
    int camera = argc > 6 ? atoi(argv[6]) : 0; /* 1, 2 = top-down (D-TOP-1) */
    vrx_top_camera top;
    vrx_sim_input in = { VRX_ZERO, VRX_ZERO, VRX_ZERO };
    vrx_chase_camera cam;
    vrx_render_scene s;
    int i;
    FILE *f;

    if (argc < 2) {
        fprintf(stderr, "usage: %s out.ppm [ticks] [circuit] [steer]\n",
                argv[0]);
        return 1;
    }
    vrx_circuit_load(circuit);
    vrx_road_marks_init_circuit(marks ? vrx_circuit_get(circuit)->road_marks : 0,
                                vrx_circuit_get(circuit)->features,
                                vrx_circuit_get(circuit)->feature_count);
    vrx_render_init(NULL);
    vrx_race_start(&race, 6, 5, VRX_RACE_LAPS_DEFAULT);
    vrx_chase_camera_reset(&cam);
    vrx_top_camera_reset(&top);
    in.throttle = VRX_ONE;
    in.steering = fx32_from_float(steer);
    memset(&s, 0, sizeof s);
    for (i = 0; i < ticks; i++) {
        if (drive) {
            vrx_determinism_drive(&race.player, &in);
        }
        vrx_race_step(&race, &in);
        vrx_scene_set_car(&s, &race.player);
        if (camera == 0) {
            vrx_chase_camera_update(&cam, &race.player, &s);
        } else {
            vrx_top_camera_update(&top, &race.player,
                                  camera == 2 ? VRX_TOP_ROTATE : VRX_TOP_FIXED,
                                  &s);
        }
    }
    s.draw_ground = s.draw_track = s.draw_scenery = 1;
    s.car_model = VRX_CAR_BMW_323CI;
    s.flat_shading = 1;
    for (i = 1; i < race.car_count; i++) {
        memset(&opp[i - 1], 0, sizeof opp[0]);
        vrx_scene_set_body(&opp[i - 1], vrx_race_body(&race, i),
                           vrx_race_tick(&race));
        opp[i - 1].car_model = (VRX_CAR_BMW_323CI + i) % VRX_CAR_SALOON_COUNT;
        opp[i - 1].flat_shading = 1;
    }
    vrx_render_set_opponents(opp, race.car_count - 1);
    vrx_render_frame(&s, fb, NULL);
    vrx_hud_draw(fb, &race.player, &race.lap[0]);
    vrx_hud_draw_race(fb, &race);
    f = fopen(argv[1], "wb");
    if (f == NULL) {
        perror(argv[1]);
        return 1;
    }
    fprintf(f, "P6\n%d %d\n255\n", VRX_RENDER_WIDTH, VRX_RENDER_HEIGHT);
    fwrite(fb, 1, sizeof fb, f);
    fclose(f);
    for (i = 0; i < race.car_count; i++) {
        const vrx_vehicle_state *b = vrx_race_body(&race, i);
        printf("car %d at %.1f %.1f %.1f\n", i,
               (double)fx32_to_float(b->position[0]),
               (double)fx32_to_float(b->position[1]),
               (double)fx32_to_float(b->position[2]));
    }
    printf("camera %.1f %.1f %.1f looking at %.1f %.1f %.1f\n",
           (double)fx32_to_float(s.camera_position[0]),
           (double)fx32_to_float(s.camera_position[1]),
           (double)fx32_to_float(s.camera_position[2]),
           (double)fx32_to_float(s.camera_target[0]),
           (double)fx32_to_float(s.camera_target[1]),
           (double)fx32_to_float(s.camera_target[2]));
    printf("tick %u\n", (unsigned)race.player.tick);
    printf("road marks %d\n", vrx_road_marks_count());
    return 0;
}
