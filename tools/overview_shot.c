/* Throwaway probe (D-TOP-2): headless screenshots of the chase and the
 * whole-circuit views, for the owner to compare. Not part of the build;
 * delete once the camera is decided.
 *
 *   overview_shot <circuit 0|1> <tick> <out-prefix>
 *
 * Runs the six-car race to <tick> with the player driven by the
 * determinism autopilot, then writes <prefix>_chase.bmp, _circuit.bmp and
 * _map.bmp (640x480, HUD on). */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ai/vrx_race.h"
#include "core/vrx_determinism.h"
#include "graphics/vrx_camera.h"
#include "graphics/vrx_car_models.h"
#include "graphics/vrx_hud.h"
#include "graphics/vrx_overview_camera.h"
#include "graphics/vrx_render.h"
#include "graphics/vrx_road_marks.h"
#include "world/vrx_circuits.h"

static vrx_race g_race;
static uint8_t g_fb[VRX_RENDER_WIDTH * VRX_RENDER_HEIGHT * 3];
static vrx_render_scene g_opp[VRX_RACE_MAX_OPPONENTS];

static void put32(FILE *f, unsigned v)
{
    fputc((int)(v & 255), f);
    fputc((int)((v >> 8) & 255), f);
    fputc((int)((v >> 16) & 255), f);
    fputc((int)((v >> 24) & 255), f);
}

static void save_bmp(const char *path)
{
    FILE *f = fopen(path, "wb");
    int y, x;
    unsigned size = VRX_RENDER_WIDTH * VRX_RENDER_HEIGHT * 3;

    if (f == NULL) {
        fprintf(stderr, "cannot write %s\n", path);
        exit(1);
    }
    fputc('B', f);
    fputc('M', f);
    put32(f, 54 + size);
    put32(f, 0);
    put32(f, 54);
    put32(f, 40);
    put32(f, VRX_RENDER_WIDTH);
    put32(f, VRX_RENDER_HEIGHT);
    put32(f, 1 | (24u << 16));
    put32(f, 0);
    put32(f, size);
    put32(f, 2835);
    put32(f, 2835);
    put32(f, 0);
    put32(f, 0);
    for (y = VRX_RENDER_HEIGHT - 1; y >= 0; y--) {
        const uint8_t *row = g_fb + (size_t)y * VRX_RENDER_WIDTH * 3;
        for (x = 0; x < VRX_RENDER_WIDTH; x++) {
            fputc(row[x * 3 + 2], f);
            fputc(row[x * 3 + 1], f);
            fputc(row[x * 3 + 0], f);
        }
    }
    fclose(f);
    printf("wrote %s\n", path);
}

int main(int argc, char **argv)
{
    static const char *const names[3] = { "chase", "circuit", "map" };
    vrx_chase_camera chase;
    vrx_overview_camera over;
    vrx_render_scene scene;
    vrx_sim_input in;
    int circuit, view, i;
    uint32_t tick;
    char path[512];

    if (argc < 4) {
        fprintf(stderr, "usage: overview_shot <circuit> <tick> <prefix>\n");
        return 2;
    }
    circuit = atoi(argv[1]);
    tick = (uint32_t)atoi(argv[2]);
    vrx_render_init(NULL);
    vrx_circuit_load(circuit);
    vrx_road_marks_init_circuit(vrx_circuit_get(circuit)->road_marks,
                                vrx_circuit_get(circuit)->features,
                                vrx_circuit_get(circuit)->feature_count);
    vrx_race_start(&g_race, 6, 5, VRX_RACE_LAPS_DEFAULT);
    vrx_chase_camera_reset(&chase);
    while (g_race.player.tick < tick) {
        vrx_determinism_drive(&g_race.player, &in);
        vrx_race_step(&g_race, &in);
    }
    printf("tick %u race hash %08x\n", (unsigned)g_race.player.tick,
           (unsigned)vrx_race_hash(&g_race));
    for (i = 1; i < g_race.car_count; i++) {
        memset(&g_opp[i - 1], 0, sizeof g_opp[i - 1]);
        vrx_scene_set_body(&g_opp[i - 1], vrx_race_body(&g_race, i),
                           vrx_race_tick(&g_race));
        g_opp[i - 1].car_model = (1 + i) % VRX_CAR_SALOON_COUNT;
        g_opp[i - 1].flat_shading = 1;
    }
    vrx_render_set_opponents(g_opp, g_race.car_count - 1);
    for (view = 0; view < 3; view++) {
        memset(&scene, 0, sizeof scene);
        vrx_scene_set_car(&scene, &g_race.player);
        scene.draw_ground = 1;
        scene.draw_track = 1;
        scene.draw_scenery = 1;
        scene.flat_shading = 1;
        vrx_chase_camera_update(&chase, &g_race.player, &scene);
        if (view > 0) {
            vrx_overview_camera_fit(&over, view == 2 ? VRX_OVERVIEW_STRAIGHT
                                                     : VRX_OVERVIEW_TILTED);
            vrx_overview_camera_apply(&over, &scene);
        }
        vrx_render_frame(&scene, g_fb, NULL);
        vrx_hud_draw(g_fb, &g_race.player, &g_race.lap[0]);
        vrx_hud_draw_race(g_fb, &g_race);
        if (view > 0) {
            vrx_overview_marker_draw(g_fb, &over, scene.car_position);
        }
        snprintf(path, sizeof path, "%s_%s.bmp", argv[3], names[view]);
        save_bmp(path);
    }
    vrx_render_shutdown();
    return 0;
}
