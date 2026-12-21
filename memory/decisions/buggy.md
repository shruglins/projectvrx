# Decisions - buggy and off-road handling (owner task 2026-12-21)

Entries are D-BUG-n.

## D-BUG-1 - Handling probe and the baseline (2026-12-21 17:19) - by: claude

- Task buggy-0. Owner: the current car on Sidewinder bounces, bottoms out
  and spins on landing (grip is fine); a buggy with its own physics comes
  later and needs numbers to be measured against.
- tools/handling_probe.c, CMake target vrx_handling_probe (SDL-free,
  vrx_core + vrx_render, not a ctest). Engine untouched.
  `build/vrx_handling_probe [sidewinder|2|figure8|1|test|0] [cars]`;
  prints one `PROBE key=value ...` line; exit 0 when the lap finished.
- The lap: vrx_circuit_load, vrx_race_start(cars, player slot cars-1, 1 lap),
  vrx_determinism_drive (aims 5 segments ahead, 11..13 m/s),
  vrx_race_step_telemetry until the player finishes (cap 180 s). Default
  cars = 1 (player alone from pole: no car contact, the pure handling
  number); cars = 6 is exactly the suite 21 lap (tests/test_sidewinder.c:
  race ticks 3723 + 180 countdown = tick 3903 as pinned). The car is chosen
  in one place, probe_run() after vrx_race_start (`/* buggy-1: select the
  car here */`).
- Metric definitions (go_tick to the player's finish tick, one sample per
  60 Hz tick, contact = telemetry wheel.in_contact):
  - stop_wt = wheel-ticks in contact with suspension_length <=
    VRX_PHYS_SUS_MIN (0.10 m); stop_t = ticks with any wheel on the stop;
    bottom_ev = ticks with a wheel on the stop after a tick with none.
  - airborne tick = all four wheels out of contact. air_t / air_s = airborne
    ticks / seconds; air_ph = runs of airborne ticks; jumps = runs of >= 6
    ticks (0.1 s); air_max = longest run (ticks).
  - landing = first tick with any wheel in contact after an airborne tick;
    jump landing = after a run of >= 6.
  - bounce: for 90 ticks (1.5 s) from each landing (cut short by the next
    flight), r = per-tick change of the mean suspension length of the four
    wheels; |r| <= 0.05 m/s (55 fx units/tick) ignored; a bounce = a sign
    change of r against the last non-ignored sign (half-cycles). bnc_tot /
    bnc_max = total / most after one landing; jbnc_* = jump landings only.
  - yaw: w = angular_velocity[1] (rad/s). yaw_max = max |w| over the lap;
    for 30 ticks (0.5 s) from each landing: yawl_max = max |w|, dyawl_max =
    max |w - w_air| (w_air = w on the last airborne tick); jyawl/jdyawl =
    jump landings only.
  - race_t = finish tick - go_tick (includes the grid-to-line run); lap_t =
    finish tick - first line crossing. wall_t = ticks with
    barrier_contact. lost: the run stops when track progress (sum of
    track_hint steps, wrapped) falls 50 segments behind its best; lost_t =
    ticks from go, lost_seg = furthest segment; metrics then cover a
    partial lap.
- Baseline, current car, 2026-12-21 17:19 (branch buggy-sidewinder-baseline
  on 6598c1f):

| run | done | race_t | lap_t | stop_wt | stop_t | bottom_ev | air_t (s) | air_ph | jumps | air_max | landings | bnc_tot | bnc_max | jbnc_tot | jbnc_max | yaw_max | yawl_max | dyawl_max | jyawl_max | jdyawl_max | wall_t |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| sidewinder 1 car | 0 (lost at 1571, seg 319) | - | - | 40 | 38 | 18 | 87 (1.45) | 10 | 6 | 21 | 10 | 31 | 10 | 21 | 10 | 1.867 | 1.226 | 1.186 | 1.031 | 1.121 | 188 |
| sidewinder 6 cars | 1 | 3723 | 3480 | 80 | 72 | 36 | 209 (3.48) | 18 | 12 | 27 | 18 | 70 | 13 | 49 | 11 | 3.129 | 2.341 | 2.166 | 1.911 | 2.024 | 330 |
| figure8 1 car | 1 | 3598 | 3501 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0.387 | 0 | 0 | 0 | 0 | 0 |
| figure8 6 cars | 1 | 3741 | 3494 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | 1.373 | 0 | 0 | 0 | 0 | 0 |

  No saturation in any run.
- The solo Sidewinder lap does not finish: about 1175 ticks after the go
  (near segment 311, coming off a crest) the car lost half its speed in 10
  ticks while yawing at 1.4 rad/s, stopped, rolled back, and the test driver
  (it cannot turn round) then drove the lap backwards. That is itself the
  baseline; the buggy should finish this run. Until then compare the 6-car
  line for full-lap totals, and the solo line per tick of running.
- The figure 8 never leaves the ground with this car (flat-ish relief): it
  is a reference for lap time and yaw only.

## D-BUG-2 - Per-car parameter table (2026-12-21 17:22) - by: claude

- Task buggy-1. The handling follows the CAR (owner, 2026-12-21: no
  per-circuit physics class). engine/physics/vrx_car_params.c/.h: a const
  fx32 table, one entry per car number = car model id (0 Autobahn 3,
  1 Henry F, 2 Bird Roadster): mass, three inertias, track half, front and
  rear wheelbase, mount drop, CG height, suspension free/min/max, spring,
  damping, cornering and slip stiffness, wheel radius and inertia per axle,
  rpm per m/s, torque scale, five total ratios, drag, brake.
- The car number is vrx_vehicle_state.car (int32 at the end of the struct,
  NOT in vrx_state_hash or vrx_race_hash, so no pin moves). 0 = saloon, so
  zero-filled states and memset test states stay the saloon; out of range
  is car 0. vrx_sim_reset_car(s, car); vrx_sim_reset = car 0.
  vrx_opponent_reset_car, vrx_race_init_cars / vrx_race_start_cars (cars[]
  per car number, NULL = all 0). PC (race_cars in platforms/pc/main.c) and
  Saturn (race_begin in sat_game.c) pass the player's model and the
  opponents' models (the ones they are drawn with) at every race start:
  the car choice is a race input on both machines. Key M / pad Y in a race
  still only changes looks until the next start.
- Saturn second CPU: the table is const and the car number travels in the
  race state it already reads, so nothing is set before sat_slave_start.
- Physics reads vrx_car_params_get(v->car) in the wheel solve, static
  equilibrium, tyres (K per axle), drivetrain (_car variants; the plain
  functions are car 0), sim step (drag, bump stop, travel limits), reset,
  and the opponent's drawn steering angle. Renderers: wheel mounts and
  travel clamp per scene->car_model (vrx_object_quads.c, vrx_render.c).
  The old macros stay as the saloon's values for tests and tools;
  gravity, load caps and bump depth stay global (format limits).
- Torque scale 1.0 is skipped (not multiplied) so the saloon stays bit
  for bit. Range limits for new entries: docs/physics.md "Per-car
  parameter table".
- Checks (2026-12-21 17:20): PC build, ctest 1/1 green with every pin
  unchanged (circuit v1 af11e9c7, figure 8, Sidewinder) and a new test
  car_params_saloons_identical (suite vehicle); PC launch OK; Saturn disc
  built; the one determinism check of this work (runner -Command 3, six-car
  15 s race, test circuit): race 873d4c00 = PC 873d4c00, SAME AS THE PC,
  0 late pictures.
- Rationale: one table, per-car values chosen at the race start, the
  saloons untouched; a car number instead of a pointer keeps the state
  plain data for both CPUs.
