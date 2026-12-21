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

## D-BUG-3 - Buggy physics, first guess (2026-12-21 17:36) - by: claude

- Task buggy-2. Car number 3 in vrx_car_params (VRX_CAR_PARAMS_BUGGY,
  = the model id VRX_CAR_BUGGY of buggy-4). Values (tune on the owner's
  drives): 800 kg; inertias yaw 1300, pitch 1000, roll 450 kg m^2; track
  1.44 m; front axle +1.10, rear -0.90 (wheelbase 2.0 m, engine behind the
  rear axle); mount at CoM height; CoM 0.50 m at ride; suspension free
  0.61, min 0.24, max 0.78 (static ~0.51 front / 0.49 rear, ~0.27 m each
  way); spring 18000 N/m; damping bump 1800, rebound 4500 N s/m; cushioned
  bump stop zone 0.08 m, rate 32000 N/m (k x^2 / zone, ~2560 N extra at the
  hard stop); cornering 30000 N/rad, slip 25000 N per m/s; wheels r 0.30
  front / 0.36 rear, inertia 1.0 / 1.6; rear drive; torque scale 0.6 (150
  N m peak); total ratios 12.6 8.4 6.3 4.2 3.15; drag 2.4; brake 9000 N.
- New parameters, switched so the saloons compute exactly as before:
  damping_rebound (= damping for the saloon; rebound when the strut
  extends), bumpstop_zone/rate (zone 0 = off), drive_front
  (VRX_CAR_SPLIT_LEVER = the D-S2d-3 load split; the buggy 0 = rear only;
  the brake keeps the load split). All within the docs/physics.md limits;
  the load caps (LOAD_MAX, the 20000 N sum on relief) still apply.
- First try had the CoM at 0.60 m (mount 0.10 m below it): on probe laps
  with 3 and 4 cars the buggy rolled over after a landing and fell through
  the ground (the engine has no body-to-ground contact), saturating. CoM
  0.50 m fixed it: all probe laps with 1..6 cars finish, no saturation.
  The model (buggy-4) was told: ground at body y -0.50, mounts at y 0.
- Probe numbers (tools/handling_probe.c, now with a car argument and a
  `drop <car> <h>` test; opponents still saloons) - current car (0) vs
  buggy (3):
  | run | car 0 | buggy |
  |---|---|---|
  | Sidewinder solo: done | no (lost at seg 319) | yes, 4115 ticks |
  | solo: bump-stop wheel-ticks / events | 40 / 18 | 0 / 0 |
  | solo: jump-landing bounces (half-cycles) | 21 (partial lap) | 22 (max 20 on one landing) |
  | solo: max yaw-rate change at landing | 1.19 rad/s | 0.93 rad/s |
  | Sidewinder 6 cars: done, race ticks | yes, 3723 | yes, 4954 |
  | 6 cars: bump-stop wheel-ticks / events | 80 / 36 | 0 / 0 |
  | 6 cars: air time | 3.48 s, 18 phases | 2.37 s, 9 phases |
  | 6 cars: jump-landing bounces, max per landing | 49, 11 | 37, 7 |
  | 6 cars: max yaw at / change at landing | 2.34 / 2.17 rad/s | 1.40 / 1.00 rad/s |
  | drop 0.8 m flat: rebounds, hard-stop ticks, peak load, settle | 2, 4, 41817 N, 1.42 s | 1, 0, 21743 N, 1.25 s |
  | drop 0.3 m | 2, 0, 23874 N, 1.00 s | 1, 0, 14218 N, 0.97 s |
  | figure 8 solo / test circuit solo | 3598 / - | 3635 / 2757 ticks |
  The probe's test driver (5 segments look-ahead, 11..13 m/s) hits the
  barrier a lot, so lap times and the lap-bounce counts are noisy between
  close parameter sets; the drop test is the clean bounce number.
- Checks: PC build, ctest green (new test buggy_rest_and_launch: ride
  height, no creep, rear drive only, 5 s launch 10..30 m/s, no
  saturation; saloon pins unchanged), Saturn disc built (shared physics).

## D-BUG-4 - Landing assist (2026-12-21 17:41) - by: claude

- Task buggy-3. vrx_car_params.landing_assist, one strength 0..1, 0 = off
  (the saloons: their step never enters it, pins unchanged). Buggy: 1.0.
- Only while all four wheels are off the ground (after the velocity
  integration, before the positions): yaw rate loses strength x 10 % per
  tick; pitch and roll rates move strength x 10 % per tick toward the rate
  that closes the attitude error in 1/6 s (gain 6 /s). Target attitude: the
  ground under the four mounts (front minus rear over the wheelbase, left
  minus right over the track; already searched for the suspension, no new
  search) on circuits with relief, level elsewhere. Only angular velocity
  changes: no speed, no steering. fx32, deterministic (engine/core/vrx_sim.c
  landing_assist()). Sign conventions checked: + pitch = nose up, + roll =
  left side up.
- CORRECTION to D-BUG-3: the probe counted the bump stop at the saloon's
  0.10 m for every car; it now uses each car's own sus_min (0.24 m for the
  buggy). Corrected buggy numbers without the assist: Sidewinder solo 6
  stop wheel-ticks / 3 events (D-BUG-3 said 0 / 0), 6 cars 11 / 7 (said
  0 / 0). Still far below the saloon's 40 / 18 and 80 / 36.
- Probe now also reports, per jump landing, the ticks from the first wheel
  down to all four (spread_max) and the landings with <= 3 ticks (flat4).
- Strength sweep, buggy (Sidewinder, field sizes 1 / 6 / 3 / 4 cars):
  | assist | max yaw-rate change at jump landing (rad/s) | spread_max (ticks) |
  |---|---|---|
  | 0 | 0.93 / 1.00 / 2.57 / 2.34 | 10 / 30 / 22 / 18 |
  | 0.6 | 0.74 / 2.02 / 1.13 / 1.25 | 13 / 7 / 19 / 16 |
  | 1.0 | 0.93 / 1.02 / 1.15 / 0.63 | 5 / 4 / 16 / 15 |
  1.0 kept. With it: solo lap 4240 ticks, 6 cars 3721 (current car 3723),
  flat landings 4 of 8, no saturation.
- Test buggy_landing_assist: 3 m up, 2 rad/s yaw, 8 degrees roll; after
  0.5 s the yaw rate is < 0.2 rad/s and the roll within 1.6 degrees, no
  speed added; a saloon keeps its yaw rate.
- Checks: PC build, ctest green, Saturn disc built.

the buggy model (task buggy-4, branch buggy-model); lower numbers belong to
the parallel physics session.

## D-BUG-20 - The buggy model and its geometry (2026-12-21 17:39) - by: claude

- Model id VRX_CAR_BUGGY = 3, name "Buggy"; VRX_CAR_MODEL_COUNT is 4. The
  menus, the Saturn's pad Y, the PC's key M and the opponents' choice use
  the new VRX_CAR_SALOON_COUNT (3), so they behave as before. The buggy is
  reached only by the PC command line ("buggy" or --car=3; it then sits on
  the saloon physics: 0.45 m CoM, so the body is 5 cm low, and the 0.25 m
  saloon suspension is the buggy's bump stop, so the wheels are drawn
  tucked up, about 0.2 m off the ground) and by the tests and probes.
  Menu: task buggy-5.
- Reference: the owner's photo of a 1969 VW dune buggy (Meyers Manx
  style). Body space as the saloons'; ground at y = -0.50 at static ride
  (CoM 0.50 m: changed from 0.60 by the physics session, buggy-2, against
  rollovers; the whole body was moved up 0.10 m with it).
- Wheels (one table, g_buggy_wheels in vrx_car_models.c): mount
  (+-0.72, 0.00, +1.10 / -0.90), radius 0.30 / 0.36, half width 0.12 /
  0.15, static length 0.51 / 0.49, travel 0.24..0.78. Wheel centre drawn at
  mount.y - (length - radius); at static ride the tyres touch the ground
  within 1 cm.
- One accessor for the renderers: `void vrx_car_model_wheel(int id, int
  wheel, vrx_car_wheel_geom *out)` (mount, radius, half_width, sus_static,
  sus_min, sus_max). The saloons get exactly the old numbers
  (vrx_phys_wheel_mount_body, 0.30, 0.10, VRX_PHYS_SUS_MIN/MAX). Both
  renderers use it: add_wheel in vrx_object_quads.c (size, side visibility,
  normal factor, travel clamp, spin rate scaled by radius) and
  vrx_car_wheel_build / vrx_car_spin_build in vrx_render.c (sizes rounded
  to whole cm so the saloons stay 0.30f / 0.10f). After the merge with the
  per-car physics table, route vrx_car_model_wheel to that table.
- Shape (cm; vrx_car_models.c and tools/car_viewer): 7 convex parts, a new
  "buggy" layout (model.layout):
  tub |x| <= 55, z -155..175, y -20..38 (clearance 0.30 m), dark cockpit
  top; soft top over the tub (windscreen glass, black roof and rear, glass
  sides, 1.40 m high overall); bumper bar (light, "chrome") z 178..186,
  |x| <= 72; four triangle-profile fenders over the wheels, outside the
  tub (front x 55..87 peak y 25, rear x 55..89 peak y 38). Head lights on
  the front fenders, tail lights on the tub's rear slope. Length 3.41 m,
  width 1.78 m over the rear fenders (a bit wider than the reference
  1.6 m, so the fenders cover the 1.44 m track's wide rear tyres).
- Parts may now stand off the centre line (part_def.x) with their own
  inner side role (inner_role); VRX_CAR_MAX_PARTS 4 -> 8. Saloon data and
  pictures unchanged.
- Saturn order, no sorting: planes x = +-0.55 (tub sides) between the tub
  and top and the wheels and fenders; y = 0.38 between tub and top;
  z = 1.77 between the bumper and the rest; z = 0.10 between front and
  rear corners; each fender's bottom between it and its wheel. Wheels are
  drawn whole (no cut at a body side); their inner cap only when the
  camera is below the CoM (seen under the tub). At bump the wheel top
  enters its fender (like the saloons' wheels at bump).
- Hidden faces (role N, covered from every normal view): the rear
  fenders' and the (lowered) front fenders' inner sides, against the tub;
  the bumper's back slope and its ends (behind the nose and the front
  fenders from above).
- Tests: test_quads "buggy: convex and split by planes" (every plane above,
  wheels outside the tub and under their fenders, on the ground, saloon
  accessor values exact), "buggy: quads within the budget", "buggy: wheels
  drawn whole" (both rings at full half width, at the clamped suspension,
  static / bump / droop); test_render "render_buggy_wheels" (PC: tyres
  show from behind, suspension moves them). Saloon results bit-identical:
  race start quads f20dac06, car quads 24 behind / 33 all round, all
  suites pass.

## D-BUG-21 - Quads: open windscreen vs soft top (2026-12-21 17:39) - by: claude

- Counted by the test "buggy: quads within the budget": the game's chase
  camera (4.4 m behind, 1.45 m over the CoM, aiming 6 m ahead at 0.9 m);
  that camera swung up to 30 degrees round the car; all round at 7.5 m and
  2.8 m (the saloon test's ring, 15 degree steps); all round low (0.3 m).
  | | chase | swung 30 deg | all round | low |
  |---|---|---|---|---|
  | soft top | 26 | 33 | 39 | 40 |
  | open windscreen | 26 | 33 | 39 | 40 |
  Both tops show 2 faces from the chase view (roof + rear, or screen back
  + top edge) and the same count elsewhere: a tie, so the soft top is kept
  (owner rule: fewer quads, soft top on a tie). The open screen's numbers
  stay in a comment next to the buggy's data.
- Before the shift of D-BUG-20 (CoM 0.60 m) the chase view was 24 for both;
  the lower CoM puts the chase camera higher over the tub, which shows two
  more faces.
- Saloons for comparison: 24 from behind, 33 all round. Getting there: the
  first shape (trapezoid fenders, 8-point tub, front fender tops above the
  hood) took 29 / 39 / 46; triangle fenders, a 6-point tub and the hidden
  faces above brought it down.
- Not measured: Saturn frame times with six buggies (the Sidewinder race).
  The static model data grew with VRX_CAR_MAX_PARTS 8 (estimated, not
  measured: about 12 KB more bss; the disc's bss is now 539264 bytes).

## D-BUG-5 - Fourth car in the menus, circuits per car (2026-12-21 17:51) - by: claude

- Task buggy-5. Car screen: four squares in the existing order, Autobahn
  3, Henry F, Bird Roadster, Buggy (VRX_MENU_CAR_SLOTS 4; the circuit
  screen keeps three). Shared layout (vrx_menu.c), so PC and Saturn match.
  The menu car views stand each car at its own ride height
  (vrx_sim_reset_car).
- Rule (owner 2026-12-21): Sidewinder is for the buggy only; the buggy may
  race every circuit. engine/world/vrx_circuits.c vrx_circuit_allows_car /
  vrx_circuit_car_for. On the circuit screen a circuit the picked car
  cannot race is drawn dim (track line and name) and cannot be selected
  (the cursor skips it); a saloon opening the screen on the Sidewinder
  lands on the first circuit it can race.
- PC: argument "buggy" (or --car=3, from buggy-4); "sidewinder" with a
  saloon starts with the buggy; C to the Sidewinder switches to the buggy;
  key M cycles the cars the circuit allows. Saturn: pad Y the same cycle;
  R/Z to the Sidewinder and every race start apply the rule (race_begin).
- Changed on purpose: M / Y used to change looks only, the race going on;
  the cars now differ in their physics (car choice is a race input,
  D-BUG-2), so M / Y start a new race with the new car.
- Checks: PC build, ctest green (menu tests: four squares, saloon stops
  before the greyed Sidewinder, buggy reaches it, cursor moved off it),
  PC launch "sidewinder" picks the buggy, Saturn disc built.

## D-BUG-6 - Field of buggies on the Sidewinder (2026-12-21 18:06) - by: claude

- Task buggy-6. Every car on the Sidewinder is a buggy (owner 2026-12-21:
  "opponents will all be buggies"). One helper picks a race's cars:
  engine/world/vrx_circuits.c vrx_circuit_race_cars(circuit, car, count,
  cars): cars[0] the player's car (vrx_circuit_car_for), the opponents the
  saloons in turn after it, or all buggies where the saloons may not race.
  PC race_cars, Saturn race_begin, the tests and the handling probe use it.
  Opponents are drawn as their physics number (vrx_race_body(..)->car), so
  looks and physics cannot disagree (PC opponent_model removed).
- Opponent pace per car, new vrx_car_params fields read by
  vrx_opponent_step: opp_accel (times skill), opp_grip_margin (steering
  grip over the line's a_lat), opp_speed (scale of the line's target speed;
  skipped when 1.0). Saloon = VRX_OPP_ACCEL 3.5, VRX_OPP_GRIP_MARGIN 1.3,
  1.0: bit for bit as before (circuit v1 873d4c00, figure 8 b59f2d76 /
  ab1c62d3 unchanged). Buggy first guess: 4.0 m/s^2 (800 kg, short gears,
  but traction-limited on dirt), grip 1.3 (owner: grip fine), speed 1.0.
- Probe (vrx_handling_probe sidewinder 6 3, new FINISH line = every car's
  finish, ticks after the go; player = probe driver, slow): opponent accel
  3.5: 3806 | 2795 3026 3244 3764 3479; 4.0: 4208 | 2750 2977 3280 3141
  3343; 4.5: 5220 | 2713 2938 3115 3227 3330. The opponents' times move
  little; the player's time is chaotic (traffic with the noisy driver;
  3.8 did not finish). Figure 8 saloons for scale: 3741 | 2402..2929.
- Re-pinned (six buggies): Sidewinder race start 6d7a7acc -> 883f424a
  (vrx_determinism.c, Saturn runner command 7,2,0 checks it); Sidewinder
  one lap 3903 eb6fa955 -> 4388 ef5f899f (tests/test_sidewinder.c).
- Quads Sidewinder test: buggies drawn; mark-for-mark pixels 1.20 % (1.0 %
  with saloons drawn on the same lap: the open frames show more road) ->
  limit raised from 1 % to 1.5 %. Most quads 566 (limit 600).
- Checks: PC build, ctest green (new "field of buggies" test), PC launch
  sidewinder, Saturn disc built. Determinism on the Saturn not re-run
  (owner: no full checklist per task).

## D-BUG-7 - Chase camera eases its height on jumps (2026-12-21 18:11) - by: claude

- Task buggy-7. Both chase cameras (PC float engine/graphics/vrx_camera.c,
  Saturn fixed point vrx_camera_fx.c) follow the car's height at 2/s while
  all four wheels hang at full droop (new vrx_sim_airborne: every
  suspension_length == the car's sus_max), then back to the normal 5/s
  linearly over 30 ticks (0.5 s) after the landing (new `calm` counter in
  both camera structs; a snap sets it to 30). Meanwhile the camera is never
  more than 1 m below the car (so it cannot end up looking up at it).
  Fully calm the old code runs unchanged (the fixed-point /12), so saloons
  on the ground get the same camera bit for bit (quads race-start hash and
  picture tests unchanged).
- Test (suite 14, "camera: eases its height on jumps"): scripted 1.6 m hop
  of 0.8 s, flown vs on wheels: camera rise 0.95 m vs 1.35 m, most lag 1.00
  m (the clamp), fixed point equal to the float camera (< 1 mm), normal
  follow 0.5 s after landing.
- Numbers are a first guess for the owner's drives (2/s, 0.5 s, 1 m).
- Checks: PC build, ctest green, PC launch sidewinder, Saturn disc built.

## D-BUG-8 - Opponent buggies jump (2026-12-21 20:40) - by: claude

- Owner 2026-12-21 19:17: his buggy feels great, but on the Sidewinder the
  other cars do not jump as his does (the light opponent model, D-S5-14 /
  D-S5-22, kept them glued to the ground). Commit "buggy-9: opponents
  jump" (task 8 of the earlier list is still not done).
- Light model kept (no full physics on the Saturn, D-S4-19). New in
  vrx_opponent.c opponent_flight, for cars with the new vrx_car_params
  field opp_air (buggy 1, saloons 0) on circuits with relief: the body
  rides on one spring and damper over the ground under its centre, with
  the car's own numbers for the four wheels (4 k / m = 90 1/s^2, bump 9,
  rebound 22.5 1/s; worked out once at reset). The spring pushes only
  while compressed (body below ride height + static sag 0.109 m), so the
  body can never be pulled down faster than gravity: it leaves the ground
  off jump lips and sharp crests, flies, lands with a dip and a bounce,
  and stops at the bump stop (sus_min). Wheels unloaded (o->air): no
  steering (the turn decays 1/8 a tick), no drive or brake, no sideways
  grip; pitch and roll ease (1/8 a tick) toward the ground below.
  velocity[1] now carries the body's vertical speed (0 for saloons).
- A first try that flew as a point mass whenever the ground fell away
  faster than 1.5 g hopped over every small hump (~22 s of air per lap per
  car); the spring model filters them as the player's suspension does.
- Saloons and flat circuits unchanged bit for bit: circuit v1 af11e9c7 /
  873d4c00, figure 8 ab1c62d3 / b59f2d76 (saloon opponents there).
- Probe (vrx_handling_probe sidewinder 6 3, player = probe driver): air
  counted as the player's (wheels at full droop): opponents 2036 ticks in
  all, 33.9 s for five cars = 6.8 s each, 23 flights each (of all 116:
  11 under 0.1 s, 35 of 0.1-0.25 s, 55 of 0.25-0.5 s, 14 longer; longest
  0.75 s); the player 1.15 s in 5 flights. The opponents go ~1.5 times
  the probe driver's speed (finish 2766..3485 vs the player's 4801), so
  they fly further off the same crests. Pace about the same: 2766 3020
  3304 3123 3485 (before 2750 2977 3280 3141 3343).
- Test lap (tests/test_sidewinder.c): body 0.9 m or more above the
  ground: player 141 ticks, opponents 1506 ticks (five cars, ~301 each);
  new check opponents > 300 ticks.
- Re-pinned: Sidewinder race start 883f424a -> 5d9597c8; one lap 4388
  ef5f899f -> 4981 e4a30711. Quads Sidewinder test: two spoiled pictures
  allowed (was one): the test driver's lap now ends twice against the
  barrier (ticks 3000, 4650), camera at the wall, PC and Saturn differ
  there as in the one before; I looked at both pictures.
- Crest hiding (D-SW-8) takes the car's real height (body position +
  roof), so a flying car is hidden or shown by its real height.
- Saturn (Ymir, runner 7,2,0, 15 s six-car start): race 5d9597c8 = PC,
  0 late of 451 pictures; physics step avg 7911 max 11280 us (before
  7016 / 9977 on the same build without flight), CPU 2 avg 15864 max
  22541 us (14079 / 18961), all avg 27765 max 33918 us (27957 / 33891).
- Checks: PC build, ctest green, PC launch sidewinder, Saturn disc built
  and the one Ymir run above.

## D-BUG-9 - Merged to local main (2026-12-21 21:55) - by: claude

- Owner 2026-12-21 20:54: "great, commit and merge to main". Everything
  was already committed on buggy-offroad (5202525). main (6ca3d20, the
  docs commit, = origin/main) was not an ancestor, so a merge commit; one
  conflict, memory/CURRENT_STATE.md, resolved by keeping main's trimmed
  file and adding the buggy status. No tests on the merge (D-HUD-2).
  main NOT pushed (owner said merge only).
