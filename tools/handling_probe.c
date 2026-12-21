/* Handling probe (buggy-0, D-BUG-1): one lap of a circuit with the
 * deterministic test driver, counting how the car lands, bounces and
 * bottoms out. Kept as a tool so later cars (the buggy, buggy-2) are
 * measured the same way.
 *
 * Usage: vrx_handling_probe [circuit] [cars]
 *   circuit: sidewinder | 2 (default), figure8 | 1, test | 0
 *   cars:    1 (default: the player alone from pole, no car contact) or
 *            2..6 (the test lap's field; the player starts last, as in
 *            tests/test_sidewinder.c with 6)
 *
 * The lap: vrx_circuit_load, vrx_race_start(cars, player slot cars-1,
 * 1 lap), vrx_determinism_drive for the player (aims 5 segments ahead,
 * holds 11..13 m/s), vrx_race_step_telemetry until the player finishes
 * (cap 180 s). One lap only (owner rule, D-MEM-9).
 *
 * Metric definitions (counted from the green light, go_tick, to the tick
 * the player finishes; one sample per sim tick, 60 Hz; wheel order
 * FL FR RL RR; "contact" = telemetry wheel.in_contact):
 *
 * - stop_wt: wheel-ticks with a wheel in contact AND suspension_length
 *   <= VRX_PHYS_SUS_MIN (0.10 m, the bump stop). stop_t: ticks with at
 *   least one wheel on the stop. bottom_ev: bottoming events = ticks with
 *   a wheel on the stop whose previous tick had none.
 * - air: a tick is airborne when all four wheels are out of contact.
 *   air_t / air_s: airborne ticks / seconds (ticks / 60). air_ph: maximal
 *   runs of airborne ticks. jumps: runs of 6 ticks (0.1 s) or more.
 *   air_max: longest run, ticks.
 * - landing: the first tick with any wheel in contact after an airborne
 *   tick. landings: all of them; a "jump landing" ends a run of >= 6.
 * - bounce: from each landing tick, for LAND_WINDOW_BOUNCE = 90 ticks
 *   (1.5 s, cut short by the next landing), r = per-tick change of the
 *   mean suspension length of the four wheels (m/tick); ticks with
 *   |r| <= BOUNCE_DEAD (0.05 m/s = 55 fx units/tick) are ignored; a
 *   bounce is a sign change of r against the last non-ignored sign
 *   (half-cycles). bnc_tot: sum over all landings; bnc_max: the most
 *   after one landing; jbnc_tot / jbnc_max: the same for jump landings.
 * - yaw: w = vehicle.angular_velocity[1] (rad/s, world vertical).
 *   yaw_max: max |w| over the whole lap. From each landing tick, for
 *   LAND_WINDOW_YAW = 30 ticks (0.5 s, cut short by the next landing):
 *   yawl_max = max |w|; dyawl_max = max |w - w_air|, w_air = w on the last
 *   airborne tick (the change of yaw rate the landing causes). Both are
 *   maxima over all landings; jyawl_max / jdyawl_max over jump landings.
 * - lap: done = 1 when the player finished. race_t = finish tick -
 *   go_tick (includes the run from the grid to the line); lap_t = finish
 *   tick - the tick the player first crossed the line.
 * - lost: the run stops early when the test driver has lost the lap:
 *   progress = the sum of the player's track_hint steps (each wrapped to
 *   +-half a lap); lost when progress falls LOST_BACK = 50 segments
 *   (23 m on Sidewinder) behind its best (spun round / driving the wrong
 *   way; the test driver cannot turn round). lost_t = ticks from go_tick,
 *   lost_seg = the furthest segment reached (track_hint). The metrics
 *   then cover go_tick .. lost_t only: a partial lap, compare with care.
 * - wall_t: ticks with player.barrier_contact set.
 *
 * SDL-free, single-threaded, engine untouched; floats only for printing. */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ai/vrx_race.h"
#include "core/vrx_determinism.h"
#include "core/vrx_sim.h"
#include "physics/vrx_car_params.h"
#include "math/fx32.h"
#include "physics/vrx_physics.h"
#include "world/vrx_circuits.h"
#include "world/vrx_track.h"

#define LAND_WINDOW_BOUNCE 90
#define LAND_WINDOW_YAW    30
#define JUMP_MIN_TICKS     6
#define BOUNCE_DEAD        55 /* fx units per tick: 0.05 m/s * 65536/60 */
#define TICK_CAP           (60 * 180)
#define LOST_BACK          50

typedef struct probe_result {
    int circuit, cars;
    int done;
    long race_t, lap_t;
    long stop_wt, stop_t, bottom_ev;
    long air_t, air_ph, jumps, air_max;
    long landings, jump_landings;
    long bnc_tot, bnc_max, jbnc_tot, jbnc_max;
    fx32 yaw_max, yawl_max, dyawl_max, jyawl_max, jdyawl_max;
    long lost_t, lost_seg, wall_t;
    /* buggy-3: jump landings, ticks from the first wheel down to all
     * four (capped at 30): the most, and how many took <= 3 ticks */
    long spread_max, flat4;
    int saturated;
} probe_result;

static fx32 fxabs(fx32 v)
{
    return v < 0 ? -v : v;
}

static vrx_race g_race;
/* buggy-9: opponents in the air (ticks, flights, longest flight) */
static long g_opp_air_t, g_opp_air_ph, g_opp_air_max;
static long g_opp_hist[4]; /* flights of <6, 6-14, 15-29, 30+ ticks */

static void probe_run(int circuit, int cars, int car, probe_result *out)
{
    vrx_race *r = &g_race;
    vrx_sim_telemetry tm;
    int t = 0, i, prev_air = 0, prev_stop = 0, air_run = 0;
    int lap_start = -1, spread = -1, spread_jump = 0;
    /* Current landing window (-1 = none). */
    int land_age = -1, land_jump = 0, last_sign = 0;
    long land_bnc = 0;
    fx32 w_air = 0, prev_sum = 0;
    long prog = 0, best = 0, best_seg = 0;
    int prev_hint, nseg;

    memset(out, 0, sizeof *out);
    out->circuit = circuit;
    out->cars = cars;
    vrx_circuit_load(circuit);
    vrx_fx32_clear_flag();
    /* vrx_race_start resets the player (vrx_race_init -> vrx_sim_reset)
     * and puts it on the grid. */
    {
        /* the game's field (buggies on the Sidewinder, buggy-6), but the
         * player's car as asked, even where the game would not allow it
         * (the saloon baseline on the Sidewinder, D-BUG-1) */
        uint8_t car_of[VRX_RACE_MAX_CARS] = { 0 };

        vrx_circuit_race_cars(circuit, car, cars, car_of);
        car_of[0] = (uint8_t)car;
        vrx_race_start_cars(r, cars, cars - 1, 1, car_of);
    }

    prev_hint = r->player.track_hint;
    nseg = vrx_track_get()->header.segment_count;

    while (r->phase != VRX_RACE_FINISHED && t++ < TICK_CAP) {
        vrx_sim_input in;
        const vrx_vehicle_state *v = &r->player.vehicle;
        int running, air, stop = 0, contact = 0;
        fx32 sum = 0, w;

        vrx_determinism_drive(&r->player, &in);
        vrx_race_step_telemetry(r, &in, &tm);
        {
            static int run[VRX_RACE_MAX_OPPONENTS];
            int k;

            for (k = 0; k + 1 < r->car_count; k++) {
                const vrx_opponent *op = &r->opponent[k];
                vrx_track_ground gr;
                /* wheels at full droop, as the player's air count */
                int hang = vrx_track_ground_at(op->body.position,
                                               op->track_hint, &gr) &&
                           op->body.position[1] - op->ride_y - gr.height >
                               vrx_car_params_get(op->body.car)->sus_max -
                                   vrx_car_params_get(op->body.car)->sus_free +
                                   fx32_div(VRX_PHYS_GRAVITY,
                                            4 * fx32_div(vrx_car_params_get(op->body.car)->spring_rate,
                                                         vrx_car_params_get(op->body.car)->mass));

                if (hang) {
                    g_opp_air_t++;
                    g_opp_air_ph += run[k] == 0;
                    run[k]++;
                    g_opp_air_max = run[k] > g_opp_air_max ? run[k]
                                                          : g_opp_air_max;
                } else {
                    if (run[k] > 0) {
                        g_opp_hist[run[k] < 6 ? 0 : run[k] < 15 ? 1
                                   : run[k] < 30 ? 2 : 3]++;
                    }
                    run[k] = 0;
                }
            }
        }
        if (getenv("PROBE_TRACE") && t % 30 == 0) {
            printf("t=%d y=%.2f yaw=%d pitch=%d roll=%d vy=%.2f seg=%d sat=%d\n", t,
                   fx32_to_float(v->position[1]), (int)v->rotation[0],
                   (int16_t)v->rotation[1], (int16_t)v->rotation[2],
                   fx32_to_float(v->velocity[1]), r->player.track_hint,
                   vrx_fx32_saturated());
        }
        running = r->phase == VRX_RACE_RUNNING ||
                  r->phase == VRX_RACE_FINISHED;
        if (lap_start < 0 && r->crossings[0] >= 1) {
            lap_start = (int)vrx_race_tick(r);
        }
        for (i = 0; i < 4; i++) {
            const vrx_wheel_telemetry *wt = &tm.wheel[i];

            sum = fx32_add(sum, wt->suspension_length);
            if (wt->in_contact) {
                contact++;
                if (wt->suspension_length <=
                    vrx_car_params_get(car)->sus_min) {
                    stop++;
                }
            }
        }
        air = contact == 0;
        w = v->angular_velocity[1];
        if (!running) {
            prev_air = air;
            prev_stop = stop > 0;
            prev_sum = sum;
            prev_hint = r->player.track_hint;
            continue;
        }

        /* Progress along the lap; stop when lost. */
        {
            int d = r->player.track_hint - prev_hint;

            d = d > nseg / 2 ? d - nseg : d < -nseg / 2 ? d + nseg : d;
            prog += d;
            prev_hint = r->player.track_hint;
            if (prog > best) {
                best = prog;
                best_seg = r->player.track_hint;
            }
            if (best - prog > LOST_BACK) {
                out->lost_t = (long)vrx_race_tick(r) - (long)r->go_tick;
                out->lost_seg = best_seg;
                break;
            }
        }
        out->wall_t += r->player.barrier_contact != 0;

        /* Bump stop. */
        out->stop_wt += stop;
        out->stop_t += stop > 0;
        out->bottom_ev += stop > 0 && !prev_stop;

        /* Air time. */
        if (fxabs(w) > out->yaw_max) {
            out->yaw_max = fxabs(w);
        }
        if (air) {
            out->air_t++;
            air_run++;
            w_air = w;
            land_age = -1; /* a new flight ends the landing window */
        } else if (prev_air) {
            /* Landing on this tick. */
            int jump = air_run >= JUMP_MIN_TICKS;

            out->air_ph++;
            out->jumps += jump;
            out->air_max = air_run > out->air_max ? air_run : out->air_max;
            out->landings++;
            out->jump_landings += jump;
            land_age = 0;
            spread = 0;
            spread_jump = jump;
            land_jump = jump;
            land_bnc = 0;
            last_sign = 0;
            air_run = 0;
        }

        /* Landing spread (buggy-3). */
        if (spread >= 0 && !air) {
            if (contact == 4 || spread >= 30) {
                if (spread_jump) {
                    out->flat4 += spread <= 3;
                    if (spread > out->spread_max) {
                        out->spread_max = spread;
                    }
                }
                spread = -1;
            } else {
                spread++;
            }
        } else if (air) {
            spread = -1;
        }

        /* Landing window: bounce and yaw. */
        if (land_age >= 0) {
            if (land_age > 0 && land_age < LAND_WINDOW_BOUNCE) {
                /* Mean change = (sum - prev) / 4. */
                fx32 rate = (fx32)((sum - prev_sum) / 4);
                int sign = rate > BOUNCE_DEAD ? 1
                           : rate < -BOUNCE_DEAD ? -1 : 0;

                if (sign != 0) {
                    if (last_sign != 0 && sign != last_sign) {
                        land_bnc++;
                        out->bnc_tot++;
                        out->jbnc_tot += land_jump;
                        if (land_bnc > out->bnc_max) {
                            out->bnc_max = land_bnc;
                        }
                        if (land_jump && land_bnc > out->jbnc_max) {
                            out->jbnc_max = land_bnc;
                        }
                    }
                    last_sign = sign;
                }
            }
            if (land_age < LAND_WINDOW_YAW) {
                fx32 a = fxabs(w), d = fxabs(fx32_sub(w, w_air));

                out->yawl_max = a > out->yawl_max ? a : out->yawl_max;
                out->dyawl_max = d > out->dyawl_max ? d : out->dyawl_max;
                if (land_jump) {
                    out->jyawl_max = a > out->jyawl_max ? a : out->jyawl_max;
                    out->jdyawl_max =
                        d > out->jdyawl_max ? d : out->jdyawl_max;
                }
            }
            land_age++;
            if (land_age >= LAND_WINDOW_BOUNCE) {
                land_age = -1;
            }
        }
        prev_air = air;
        prev_stop = stop > 0;
        prev_sum = sum;
    }
    out->done = r->phase == VRX_RACE_FINISHED;
    if (out->done) {
        out->race_t = (long)r->finish_tick[0] - (long)r->go_tick;
        out->lap_t = lap_start >= 0 ? (long)r->finish_tick[0] - lap_start
                                    : -1;
    }
    out->saturated = vrx_fx32_saturated();
}

static const char *circuit_name(int c)
{
    return c == VRX_CIRCUIT_SIDEWINDER ? "sidewinder"
           : c == VRX_CIRCUIT_OFFROAD_8 ? "figure8" : "test";
}

static double f(fx32 v)
{
    return (double)v / 65536.0;
}


/* buggy-2: drop test on flat ground (circuit v1 is flat). The car starts
 * `h` metres above its ride height, at rest; for 4 s count the rebounds
 * (sign changes of the vertical speed beyond 0.05 m/s), the ticks on the
 * hard travel limit, the peak load sum and when it settles (|vy| < 0.02
 * m/s from then on). Same numbers on every machine (fx32). */
static void drop_test(int car, float h)
{
    vrx_sim_state s;
    vrx_sim_input in = { 0, 0, 0 };
    vrx_sim_telemetry tm;
    int t, sign = 0, flips = 0, stop = 0, settle = 0;
    int64_t peak = 0;
    const fx32 dead = 3277, calm = 1311;

    vrx_circuit_load(VRX_CIRCUIT_TEST);
    vrx_sim_reset_car(&s, car);
    s.vehicle.position[1] += fx32_from_float(h);
    for (t = 0; t < 240; t++) {
        fx32 vy;
        int64_t sum = 0;
        int w;

        vrx_sim_step_telemetry(&s, &in, &tm);
        vy = s.vehicle.velocity[1];
        for (w = 0; w < 4; w++) {
            sum += tm.wheel[w].load;
            if (tm.wheel[w].in_contact &&
                tm.wheel[w].suspension_length <=
                    vrx_car_params_get(car)->sus_min) {
                stop++;
            }
        }
        if (sum > peak) {
            peak = sum;
        }
        if (vy > dead || vy < -dead) {
            int sg = vy > 0 ? 1 : -1;

            if (sign != 0 && sg != sign) {
                flips++;
            }
            sign = sg;
        }
        if (vy > calm || vy < -calm) {
            settle = t + 1;
        }
    }
    printf("DROP car=%d h=%.2f rebounds=%d stop_wt=%d peak_load=%.0f "
           "settle_s=%.2f\n", car, h, flips, stop, (double)peak / 65536.0,
           settle / 60.0);
}

int main(int argc, char **argv)
{
    int circuit = VRX_CIRCUIT_SIDEWINDER, cars = 1, car = 0;
    probe_result p;

    if (argc > 2 && strcmp(argv[1], "drop") == 0) {
        drop_test(atoi(argv[2]), argc > 3 ? (float)atof(argv[3]) : 0.5f);
        return 0;
    }
    if (argc > 1) {
        if (strcmp(argv[1], "figure8") == 0 || strcmp(argv[1], "1") == 0) {
            circuit = VRX_CIRCUIT_OFFROAD_8;
        } else if (strcmp(argv[1], "test") == 0 ||
                   strcmp(argv[1], "0") == 0) {
            circuit = VRX_CIRCUIT_TEST;
        } else if (strcmp(argv[1], "sidewinder") != 0 &&
                   strcmp(argv[1], "2") != 0) {
            fprintf(stderr, "usage: %s [sidewinder|figure8|test] [cars] [car]\n",
                    argv[0]);
            return 2;
        }
    }
    if (argc > 2) {
        cars = atoi(argv[2]);
        cars = cars < 1 ? 1 : cars > VRX_RACE_MAX_CARS ? VRX_RACE_MAX_CARS
                                                       : cars;
    }
    if (argc > 3) {
        car = atoi(argv[3]); /* car number (vrx_car_params): 3 = buggy */
    }
    probe_run(circuit, cars, car, &p);
    printf("PROBE car=%d circuit=%s cars=%d done=%d race_t=%ld lap_t=%ld "
           "stop_wt=%ld stop_t=%ld bottom_ev=%ld "
           "air_t=%ld air_s=%.2f air_ph=%ld jumps=%ld air_max=%ld "
           "landings=%ld jlandings=%ld bnc_tot=%ld bnc_max=%ld "
           "jbnc_tot=%ld jbnc_max=%ld yaw_max=%.3f yawl_max=%.3f "
           "dyawl_max=%.3f jyawl_max=%.3f jdyawl_max=%.3f wall_t=%ld "
           "lost_t=%ld lost_seg=%ld spread_max=%ld flat4=%ld sat=%d\n",
           car, circuit_name(p.circuit), p.cars, p.done, p.race_t, p.lap_t,
           p.stop_wt, p.stop_t, p.bottom_ev, p.air_t, p.air_t / 60.0,
           p.air_ph, p.jumps, p.air_max, p.landings, p.jump_landings,
           p.bnc_tot, p.bnc_max, p.jbnc_tot, p.jbnc_max, f(p.yaw_max),
           f(p.yawl_max), f(p.dyawl_max), f(p.jyawl_max), f(p.jdyawl_max),
           p.wall_t, p.lost_t, p.lost_seg, p.spread_max, p.flat4,
           p.saturated);
    {
        /* buggy-6: every car's finish, ticks after the go (0 = not) */
        int k;

        printf("FINISH");
        for (k = 0; k < g_race.car_count; k++) {
            printf(" %ld", g_race.finish_place[k] != 0
                               ? (long)g_race.finish_tick[k] -
                                     (long)g_race.go_tick
                               : 0L);
        }
        printf("\n");
    }
    printf("OPP_FLIGHTS <6:%ld 6-14:%ld 15-29:%ld 30+:%ld\n", g_opp_hist[0],
           g_opp_hist[1], g_opp_hist[2], g_opp_hist[3]);
    printf("OPP_AIR ticks=%ld s=%.2f flights=%ld longest=%ld (all %d opponents)\n",
           g_opp_air_t, g_opp_air_t / 60.0, g_opp_air_ph, g_opp_air_max,
           g_race.car_count - 1);
    return p.done ? 0 : 1;
}
