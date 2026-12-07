# Project VRX - Development Roadmap & Subproject Plan

Status legend: [ ] pending | [~] in progress | [x] done

## Working method
- One subproject at a time. Each subproject ends with passing tests and a short
  status note appended to this file (decisions made, deviations from spec).
- Keep each chat session scoped to one subproject (context window is short).
- Spec of record: `Project_VRX_Technical_Specification_v0.1.md`.
  Detailed task lists live in `docs/tasks/`.

## Subproject map

### S0 - Repository skeleton                                [x]  (2026-12-06)
Task list: docs/tasks/S0_repo_skeleton.md
- CMake C99 PC build producing a minimal executable + automated test runner.
- Directory layout per spec section 13. Docs stubs.
Exit: `cmake --build` produces `vrx` and `vrx_tests`; tests runner reports 0 failures.

### S1 - Core mathematics (spec Milestone 1)                [x]  (2026-12-07)
Split into three sub-subprojects to keep sessions small:

#### S1a - Conventions + fixed-point core                   [x]  (2026-12-06)
Task list: docs/tasks/S1a_fixed_point.md
- docs/coordinate_system.md: units, axes, handedness, angle conventions.
- fx32 type (Q16.16), conversions, safe mul/div with 64-bit intermediates,
  saturation, overflow detection.
- Unit tests incl. boundary/overflow cases (spec section 16).
Exit: fixed-point ops pass tests over intended racing-world ranges.
Status note: done, 11 tests / 1082 checks pass, ctest 1/1. Conventions
decided: left-handed frame (+X right, +Y up, +Z forward), yaw/pitch/roll
signs fixed, angles in 16-bit turn units, vehicle state in world frame;
Q16.16 round-to-nearest, saturating ops with sticky flag, VRX_FP_CHECK_OVERFLOW
traps (verified). No deviations from spec; details in docs/fixed_point.md
and docs/coordinate_system.md.

#### S1b - Vectors, matrices, trig                          [x]  (2026-12-07)
Task list: docs/tasks/S1b_vector_matrix_trig.md
- Fixed-point vec3/mat3, rotations, 16-bit wrapping turn units,
  trig lookup table with tested accuracy.
- Comparison harness vs floating-point reference (spec section 6).
Exit: math ops match FP reference within documented tolerance.
Status note: done, 32 tests / 419747 checks pass (harness selftest, S1a
suite, trig/vec3/mat3), ctest 1/1. Measured vs FP reference: sin/cos 0.511
units (exhaustive full turn), atan2 0.582 turn units, len 0.464 units - all
inside the 1-unit trig / 2-unit composed tolerances. Wide intermediates via
fx32_from_q32 + new fx32_from_q64_sum3 (saturating int64 partial sums).
Details in docs/fixed_point.md (S1b section). No deviations from spec.

#### S1c - Deterministic simulation harness                 [x]  (2026-12-07)
Task list: docs/tasks/S1c_sim_harness.md
- 60 Hz fixed-timestep accumulator loop, vehicle state struct (spec 8.1),
  straight-line acceleration/braking test, telemetry text dump, determinism check.
Exit: identical inputs -> bit-identical state over N ticks.
Status note: done, 8 new tests in tests/test_vehicle.c (suite: 40 tests,
ctest 1/1), Milestone 1 complete. engine/core/vrx_sim.[ch]: SimState =
integer tick counter + spec 8.1 vehicle struct (world frame, SI, fx_turn
angles); dt = 1092 Q16.16 units (-0.024% vs 1/60, integration-only); PC
driver schedules from integer ms via floor(ms*3/50) - exact, drift-free, no
remainder accumulator. Placeholder physics: 8000 N thrust / 12000 N brake /
quadratic drag c=2.0 / 1200 kg, v clamped >= 0, straight line along +Z;
no fx32 saturation (sticky-flag checks + VRX_FP_CHECK_OVERFLOW demo run
clean). Telemetry: pure formatter in core (no I/O in the engine library),
stdout dump at 10 Hz from the PC driver. Determinism verified: two identical
scenario runs memcmp-equal + byte-identical telemetry; two PC runs
byte-identical stdout. Conventions in docs/sim_harness.md. No spec
deviations.

### S2 - Vehicle simulation (spec Milestone 2)              [ ]
Task list: docs/tasks/S2_vehicle_sim.md  (written when S1 done)
- Chassis integration, 4 wheel contacts, tyre forces + friction circle,
  simplified suspension, automatic 5-speed drivetrain, debug telemetry view.
Exit: car accelerates, brakes, corners and slides in a test environment;
handling characteristics of spec 8.5 demonstrable.

### S3 - PC renderer and track (spec Milestone 3)           [ ]
To be split further when reached (renderer / track generation / camera / HUD).
Exit: complete playable lap on test circuit (Prototype 01, spec section 14).

### S4 - Saturn port (Milestone 4)                          [ ] deferred
### S5 - Racing features (Milestone 5)                      [ ] deferred
### S6 - 32X feasibility (Milestone 6)                      [ ] deferred

## Decision log
- 2026-12-06: Project started from spec v0.1. Chose incremental subproject
  plan above. M1 split into S1a/S1b/S1c. Saturn work deferred until S3 exit.
- 2026-12-06 (S0 done): Toolchain for this machine = Zig 0.17.1 `zig cc`
  (C:\Users\admin\tools\zig-x86_64-windows-0.17.1, wrapper bats in
  C:\Users\admin\tools\vrx-toolchain, regenerable via tools/setup_toolchain.bat),
  CMake 4.3.3 + Ninja, portable MinGit at C:\Users\admin\tools\mingit.
  Build: cmake -S . -B build -G Ninja -DCMAKE_C_COMPILER=<wrap>\zig-cc.bat
  -DCMAKE_AR=<wrap>\zig-ar.bat; vrx.exe + vrx_tests.exe pass, ctest 1/1.
- 2026-12-06 (toolchain update): Git for Windows, CMake and Zig added to the
  system/user PATH (verified: git 2.56.1, cmake 4.3.3, zig 0.17.1). Prefer
  plain `git`, `cmake`, `zig cc` on future machines/sessions; the
  C:\Users\admin\tools\mingit portable copy and vrx-toolchain wrappers remain
  as fallbacks only. Note: some isolated shells still lack cmake/zig on PATH;
  full paths used: "C:\Program Files\CMake\bin\cmake.exe" and
  C:\Users\admin\tools\zig-x86_64-windows-0.17.1\zig.exe (zig needs
  ZIG_GLOBAL_CACHE_DIR set when AppData is unavailable).
- 2026-12-06 (S1a done): Numeric conventions fixed - left-handed world frame
  (+X right, +Y up, +Z forward), gravity -Y; yaw +Y positive=right, pitch +X
  nose-up, roll +Z right-side-down; angles in 16-bit wrapping turn units
  (1 turn = 65536); vehicle state stored in world frame, body-frame derived
  on demand. Q16.16: round-to-nearest ties away from zero, saturating add/sub/
  mul/div (64-bit intermediates) with sticky overflow flag; div-by-zero ->
  saturated extreme signed by numerator; -DVRX_FP_CHECK_OVERFLOW=1 aborts on
  saturation/zero-div (verified). Error budget 0.5 unit/op, 2 unit for
  composed S1b ops. See docs/coordinate_system.md, docs/fixed_point.md.
- 2026-12-07 (S1b done, trig): turn-unit-indexed LUTs - quarter-wave sine
  (1025 entries @ 2^22 scale, 16-turn-unit cells, linear interpolation, one
  final rounding) and atan-ratio (257 entries, rho in [0,1]) - superseding
  the S1a parenthetical hint about fixed-point radians in
  docs/coordinate_system.md; no libm, no runtime table generation. atan2
  folds to the first octant, returns [0,65536) turn units measured from +X
  toward +Y, atan2(0,0) defined as 0. Measured max errors 0.511 units
  (sin/cos, exhaustive) / 0.582 turn units (atan2) - recorded in
  docs/fixed_point.md.
- 2026-12-07 (S1b done, vectors/matrices): cross product in the binding
  left-handed form (+X cross +Y = -Z) per docs/coordinate_system.md. Euler
  composition intrinsic Ry*Rx*Rz (yaw->pitch->roll), signs verified against
  the docs; row-major mat3; orthonormalise returns the input unchanged on
  rank-deficient rows. Wide intermediates: fx32_from_q32 for single Q32.32
  values (cross diffs always fit), new fx32_from_q64_sum3 for three-product
  sums (dot/len_sq, mat3 mul/xform) with saturating int64 partial sums -
  clean saturation instead of int64 overflow for extreme components. len via
  digit-by-digit integer sqrt of len_sq<<16 with one rounding step; range
  caveat: len_sq/dot/cross are m^2 quantities that saturate beyond
  +/-32767.99 (lengths in range up to ~181 m). fp_ref.c lives in tests/ and
  is never linked into the engine library.
- 2026-12-07 (S1c done): Timing representation - simulation time is the
  integer tick counter (uint32); VRX_SIM_DT = 1092 Q16.16 units (round(65536/60),
  -0.024% vs 1/60) used only inside fx32 integration steps. PC accumulator
  schedules from integer elapsed ms via floor(ms*3/50) (= 60/1000 reduced):
  exact, drift-free, and the 50/3 ms sub-tick fraction is absorbed by the
  floor division, so no remainder accumulator is needed; late frames owe
  ticks, capped at MAX_TICKS_PER_FRAME per iteration. No double for sim
  time anywhere (spec 7). State: spec 8.1 struct with S1a conventions -
  world frame, SI units, Euler angles as fx_turn turn units (spec sketch's
  fx32 rotation delegated by spec), steering in turn units, throttle/brake
  dimensionless 0..1 Q16.16 clamped in step, mass kg / forces N. Placeholder
  physics: constant thrust 8000 N (+Z), brake 12000 N opposing motion,
  quadratic drag c = 2.0 N/(m/s)^2, mass 1200 kg, v clamped >= 0 (no reverse
  until S2); drag-limited top speed ~63 m/s. Range safety: v^2 fits Q16.16
  up to v <= 181 m/s so the drag path needs no wide helper; net force bounded
  ~12000 N << 32768 N fx32 force range; verified no sticky-flag saturation
  and a VRX_FP_CHECK_OVERFLOW=1 demo run completes clean. Telemetry: engine
  library does no I/O - vrx_sim_telemetry_format() writes into a caller
  buffer (tick, time_ms = tick*1000/60, position, speed); PC driver dumps to
  stdout at 10 Hz; tests compare buffers/bytes. Determinism: vrx_sim_step is
  a pure function of (state, input); verified bit-identical states +
  byte-identical telemetry across runs, and byte-identical stdout across two
  PC driver runs. Details in docs/sim_harness.md. Milestone 1 complete.
