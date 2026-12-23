/* Project VRX on the Saturn (S4). Build and run: docs/saturn_build.md. */

#include <yaul.h>

#include "sat_check.h"
#include "sat_game.h"
#include "sat_host.h"
#include "sat_low.h"
#include "sat_lwram.h"
#include "sat_sky.h"
#include "sat_slave.h"
#include "sat_sound.h"
#include "sat_time.h"
#include "sat_video.h"
#include "world/vrx_circuits.h"

/* First command byte from the test runner; without one the game starts. */
enum {
    COMMAND_GAME = 0,
    COMMAND_CHECK = 1,
    COMMAND_LAPS = 2,
    COMMAND_RACE = 3,
    COMMAND_OFFROAD_RACE = 4,
    COMMAND_OFFROAD_LAP = 5,
    COMMAND_MENU = 6,
    COMMAND_CAMERA_RACE = 7, /* circuit, camera, seconds, night, weather,
                              * high-res (D-CAMSW-4, D-NGT-5, D-NGT-7) */
    COMMAND_REPLAY = 8,      /* circuit, seconds, weather, high-res
                              * (D-CRR-13) */
    COMMAND_FEATURE = 9      /* SAT_FEATURE_*, circuit, seconds, night */
};

/* Without its second part the program cannot go on (D-LOW-1). */
static void low_failed(void)
{
    dbgio_puts("\n CANNOT READ THE DISC\n\n Please clean it and start again.\n");
    dbgio_flush();
    while (true) {
        vdp2_sync();
        vdp2_sync_wait();
    }
}

int main(void)
{
    dbgio_init();
    dbgio_dev_default_init(DBGIO_DEV_VDP2_ASYNC);
    dbgio_dev_font_load();
    sat_time_init();
    sat_slave_init(); /* the physics runs there (D-S5-33) */
    if (!sat_low_load()) {
        low_failed();
    }
    sat_sound_init();
    sat_sky_init();
    sat_host_init();
    smpc_peripheral_init();

    switch (sat_host_command(0)) {
    case COMMAND_CHECK:
        sat_check_run();
        break;
    case COMMAND_LAPS:
        sat_game_run_laps(sat_host_command(1), sat_host_command(2) != 0);
        break;
    case COMMAND_RACE:
        sat_game_run_race(VRX_CIRCUIT_TEST, sat_host_command(1));
        break;
    case COMMAND_OFFROAD_RACE:
        sat_game_run_race(VRX_CIRCUIT_OFFROAD_8, sat_host_command(1));
        break;
    case COMMAND_MENU:
        sat_game_run_menu(sat_host_command(1), sat_host_command(2),
                          sat_host_command(3));
        break;
    case COMMAND_CAMERA_RACE:
        sat_game_set_high_res(sat_host_command(6) != 0);
        sat_game_set_weather(sat_host_command(5));
        sat_game_run_race_camera(sat_host_command(1), sat_host_command(2),
                                 sat_host_command(3), sat_host_command(4));
        break;
    case COMMAND_REPLAY:
        sat_game_set_high_res(sat_host_command(4) != 0);
        sat_game_set_weather(sat_host_command(3));
        sat_game_run_replay(sat_host_command(1), sat_host_command(2));
        break;
    case COMMAND_FEATURE:
        sat_game_run_feature(sat_host_command(1), sat_host_command(2),
                             sat_host_command(3), sat_host_command(4));
        break;
    case COMMAND_OFFROAD_LAP:
        sat_game_run_offroad_lap(sat_host_command(1));
        break;
    default:
        sat_game_run();
        break;
    }
    sat_host_done();

    while (true) {
        vdp2_sync();
        vdp2_sync_wait();
    }
}

void user_init(void)
{
    sat_lwram_init();
    /* 352x240 also sets the CPUs to 28.64 MHz (D-S5-34), before the second
     * CPU starts. */
#ifdef VRX_SCREEN_WIDE
    vdp2_tvmd_display_res_set(VDP2_TVMD_INTERLACE_NONE,
                              VDP2_TVMD_HORZ_NORMAL_B, VDP2_TVMD_VERT_240);
#else
    vdp2_tvmd_display_res_set(VDP2_TVMD_INTERLACE_NONE,
                              VDP2_TVMD_HORZ_NORMAL_A, VDP2_TVMD_VERT_224);
#endif
    sat_video_init();
    vdp2_tvmd_display_set();
}
