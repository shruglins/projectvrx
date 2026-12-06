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

### S1 - Core mathematics (spec Milestone 1)                [ ]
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

#### S1b - Vectors, matrices, trig                          [ ]
Task list: docs/tasks/S1b_vector_matrix_trig.md
- Fixed-point vec3/mat3, rotations, 16-bit wrapping turn units,
  trig lookup table with tested accuracy.
- Comparison harness vs floating-point reference (spec section 6).
Exit: math ops match FP reference within documented tolerance.

#### S1c - Deterministic simulation harness                 [ ]
Task list: docs/tasks/S1c_sim_harness.md
- 60 Hz fixed-timestep accumulator loop, vehicle state struct (spec 8.1),
  straight-line acceleration/braking test, telemetry text dump, determinism check.
Exit: identical inputs -> bit-identical state over N ticks.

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
