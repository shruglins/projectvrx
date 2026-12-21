# Decisions - buggy and off-road handling (owner task 2026-12-21)

Entries are D-BUG-n.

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
