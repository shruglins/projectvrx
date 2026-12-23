#ifndef VRX_SAT_GAME_H
#define VRX_SAT_GAME_H

/* Game loop (S4-3, D-S4-14): 60 Hz ticks counted by the vertical blank, one
 * picture every two blanks (30 FPS). A late picture is followed by more
 * ticks, so the car and the lap clock keep real time. The ticks run on the
 * second CPU while this one draws the picture before (D-S5-33).
 *
 * Pad 1: left/right steer, A or C throttle, B brake and, held at a
 * standstill, reverse; R, Z or X held looks back (D-CRR-11); START the pause
 * menu (continue, restart, quit, D-PAU-1), or after the finish on to the
 * result, which comes by itself after 5 s (D-CRR-10); L alone (on release) the next camera
 * (D-CAMSW-1); Y the next car. With L held: Y the next circuit and a new
 * race on it, X the stage times, R or Z the determinism check. With MANUAL
 * in the options the D-pad's up and down shift the gears (D-SFT-1). Pad 2 is
 * the second player's (D-SFT-4), and works the menus too. */

#include <stdbool.h>

/* The intro and the title (D-SHOW-1), the pre-race menus (D-MENU-1..3), then drive with the pad. Career races
 * (D-CRR-4) and arcade races go back to the menus after each one. Never
 * returns.
 *
 * In a career race Y and the determinism check are off; quitting it counts
 * as last place. */
void sat_game_run(void);

/* Drive VRX_DETERMINISM_LAPS laps with the shared test driver and report
 * lap times, final state and stage times to the runner. extra_cars (0..5)
 * adds fully simulated and drawn cars as a load test (S4-8). */
void sat_game_run_laps(int extra_cars, bool show_times_page);

/* The weather (vrx_weather) of the runner's races after this; dry at boot. */
void sat_game_set_weather(int weather);

/* The same for high-res races (D-OPT-2), which are off without it. */
void sat_game_set_high_res(bool on);

/* The start of the real six-car race on `circuit` (vrx_circuits.h), when the cars are packed together:
 * `seconds` (0 = 15) from the release, the test driver as the player. The
 * report has the stage times, the parts inside the engine on a "profile"
 * disc, and for 15 s the check against the PC. */
void sat_game_run_race(int circuit, unsigned seconds);

/* A one-lap race on the off-road figure 8 from the grid, the test driver as
 * the player: alone (cars 0 or 1) or the six-car field (6). The same report,
 * checked against the PC. */
void sat_game_run_offroad_lap(int cars);

/* The pre-race menus driven by a script (D-MENU-3): screen 0 main, 1 car
 * (car `car` selected), 2 circuit (`circuit` selected) shown for 20 s; 3
 * picks both, dry weather, and runs the first 15 s of that race like sat_game_run_race,
 * with its check against the PC. Reports the menu's picture times. */
void sat_game_run_menu(int screen, int car, int circuit);

/* sat_game_run_race, at night if `night` (D-NGT-5), with camera `mode` (vrx_camera_mode.h) instead of the
 * chase camera, and the time the camera's setup takes (D-CAMSW-4). */
void sat_game_run_race_camera(int circuit, int mode, unsigned seconds,
                              int night);

/* The replay (D-CRR-13): `seconds` of a race with the pedals and the wheel
 * worked by a clock instead of the pad, then its replay from the trackside
 * cameras, and whether both ended the same. */
void sat_game_run_replay(int circuit, unsigned seconds);

/* The newer parts for pictures and times (D-SFT-5), without a pad and
 * without the saves: a race of two players, a time trial (both `seconds`
 * long, 0 = 15, with the test driver), the intro (then the title and the
 * demo in turns, without an end), the title, a demo, the podium. */
enum { SAT_FEATURE_TWO, SAT_FEATURE_TIME_TRIAL, SAT_FEATURE_INTRO,
       SAT_FEATURE_TITLE, SAT_FEATURE_DEMO, SAT_FEATURE_PODIUM,
       /* A time trial of 10 s or more, then its ghost and the records
        * saved and loaded (in the runner's own copy of the saves). */
       SAT_FEATURE_SAVES };
void sat_game_run_feature(int kind, int circuit, unsigned seconds, int night);

#endif /* VRX_SAT_GAME_H */
