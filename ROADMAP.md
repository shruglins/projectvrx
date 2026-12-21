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

### S2 - Vehicle simulation (spec Milestone 2)              [x]  (2026-12-15)
Task list: docs/tasks/S2_vehicle_sim.md (split S2 into S2a-S2e, 2026-12-08)
- Chassis integration, 4 wheel contacts, tyre forces + friction circle,
  simplified suspension, automatic 5-speed drivetrain, debug telemetry view.
Exit: car accelerates, brakes, corners and slides in a test environment;
handling characteristics of spec 8.5 demonstrable.
Status note: M2 EXIT declared 2026-12-15 (D-S2e-5, owner-approved): exit
criteria verified met - accelerate/brake/corner/slide scenario tests
(deterministic, no fx32 saturation), ctest green (9 suites / 70 tests /
160708 checks), spec 8.5 balance characterized + pinned (near-neutral,
K ~ +0.00095 rad/(m/s^2)). Debug telemetry view (spec 14) deferred to S3
(D-S2e-4); steering rack + full D-S2d-9 battery in backlog (D-S2d-10).

#### S2a - Rigid-body chassis integration                   [x]  (2026-12-08)
Status note: done, 10 new tests in tests/test_physics.c (suite: 50 tests,
ctest 1/1). engine/physics/vrx_physics.[ch]: power-consistent moment
(generator form, NOT fx_vec3_cross - yaw axis sign-flipped, see decision log
and docs/physics.md), body->world offset transform via S1b fx_mat3/fx_trig,
semi-implicit Euler (velocities from pre-update force/moment, then positions
/rotations; S1c v>=0 clamp kept between phases), diagonal inertia with
pitch/roll added to the state (placeholder 1800/2000/550 kg m^2, non-zero by
construction in vrx_sim_reset). Straight-line path reproduces S1c exactly
(lateral/angular/rotation state stays bit-zero); determinism bit-identical;
no saturation in any scenario + VRX_FP_CHECK_OVERFLOW demo run clean. PC
driver extended to 15 s: accel, brake, then a 3 s cornering preview (4000 N
body-following force 0.75 m left of CoM). Conventions: docs/physics.md.

#### S2b - Wheels and suspension                            [x]  (2026-12-08)
Status note: done at unit level, 8 new tests in tests/test_suspension.c
(suite: 58 tests, ctest 1/1). engine/physics/vrx_physics.[ch] (09bea68):
wheel_mount_body (spec 8.1 body-frame offsets), point_velocity (velocity dual
of vrx_phys_moment, power-consistent), wheel_solve (ray/plane against
y=ground, travel clamps [0.10, 0.40] m, load clamp 30 kN held in int64 so the
path never saturates, airborne on reach cutoff down.y <= -0.1 or out-of-
travel), suspension_forces/_static (lever-rule equilibrium). Constants:
k=30 kN/m, c=2.7 kN s/m (zeta ~ 0.45). Verified: random 64-state engine-vs-
double-reference loop (max load error < 1 N vs TOL_LOAD 200 N), no fx32
saturation (sticky-flag checks), static lever rule matches reference. Test-fix
session 2026-12-08: the 4 failing tests were TEST bugs (raw fx_turn counts
passed to double-turn refs; double-scaled 85-deg roll; hand-calc expectations
inconsistent with their own 3-wheel setup; bogus vertical-dominance check at
pitch 120 deg) - engine re-verified correct by probe BEFORE the fixes and
left untouched. Follow-up (not gating the [x], first action in
memory/CURRENT_STATE.md): sim-level wiring - vrx_sim_reset ride height via
vrx_phys_suspension_static + suspension forces in vrx_sim_step - so the
accel/brake weight-transfer exit demo lands with S2c/S2e integration. Follow-up completion 2026-12-09 (D-S2b-6/7/8): sim-level wiring landed -
vrx_sim_reset places the car at the static-equilibrium height/pitch from
vrx_phys_suspension_static (not y=0); vrx_sim_step applies suspension
forces along the body up-axis plus placeholder thrust/brake at ground
level with the CG_HEIGHT lever arm and the no-reverse clamp. Probe-found
artifact fixed in the engine: the damper compression rate was the full
v_mount . down_axis dot product, which adds v_z*sin(pitch) - the ray
contact point slides along the ground as the car moves and that sliding is
not suspension compression (63 m/s + 0.25 deg pitch = ~745 N/wheel
spurious; ride height drifted 28 mm under accel, settled 25 mm low at
terminal velocity). comp_rate is now v_mount.y / down_axis.y (D-S2b-8);
engine and double reference updated together. After the fix: ride height
holds within ~3 mm through 6 s accel; a 60 s full-throttle run returns to
exact static equilibrium. Documented placeholder behavior: the tilted
up-axis leaves an unbalanced horizontal component (nose-heavy static
pitch -> ~0.044 m/s^2 forward creep, drag-capped ~5 m/s) until S2c tyre
shear lands. System-level tests added (system_ground_tracking,
system_weight_transfer, system_determinism_mixed_inputs); all suites green.

#### S2c - Tyres                                          [x]  (2026-12-14, frozen)
Status note: landed 2026-12-10 (D-S2c-3), validated + frozen (D-S2c-6:
C_alpha 40 kN/rad confirmed, skidpad within ~9% of the bicycle model in
the linear region, blend reproducing test, idle creep resolved). Doc
boxes reconciled at M2 exit (2026-12-15). Per-surface mu deferred to S3
(D-S2e-3). Do not retune.
#### S2d - Drivetrain and steering                           [x]  (2026-12-14, S2d-lean D-S2d-10)
Status note: re-scoped lean (D-S2d-10) - focus: finalize S2d-1 (drivetrain WIP
+ re-pin the 5 stale bands + 3 minimal tests) -> S2e lean -> S3 renderer
first, so the car is drivable on PC sooner. Backlog (revisit): S2d-2
rate-limited steering rack, full D-S2d-9 test battery, docs updates.
S2c frozen and validated (D-S2c-6). S2d-1 finalized green (876597c);
feature scope done per D-S2d-1..8. S2 closed at M2 exit (D-S2e-5);
deferred scope stays backlog, not discarded.
#### S2e - Integration, telemetry view, Milestone 2 exit     [x]  (2026-12-15, M2 exit declared)
Lean order (D-S2d-10): (a) keyboard PC driver + telemetry (gear/rpm/speed)
first - the PC iteration loop [DONE 2026-12-14, d462914, D-S2e-1: driver-side
only, live drive test verified]; (b) scenario tests + handling balance second
- decision pass DONE 2026-12-14 (D-S2e-2/3/4: 4 M2-exit scenarios + balance
test in tests/test_scenarios.c, zero engine code; balance = characterize +
pin, no retune; spec 14 debug view deferred to S3). S2e-b-1 landed
(b72d885); M2 exit declared 2026-12-15 (D-S2e-5). Spec 14 debug view -> S3
(D-S2e-4).

### S3 - PC renderer and track (spec Milestone 3)           [x]
Split 2026-12-16 (D-S3-5, task doc docs/tasks/S3_pc_renderer.md): S3a
renderer foundation / S3b track generation / S3c camera+HUD+lap timing /
S3d debug view+car model+scenery. Renderer = CPU software rasterizer on
small3dlib (Proposal 1, owner-approved, D-S3-1; Vulkan rejected: no SDK
on this machine + would hide the Saturn CPU pipeline). Lean order
(D-S2d-10): renderer first (window/track/car drawn from sim state).
Exit: complete playable lap on test circuit (Prototype 01, spec section 14).
Done: code 2026-12-19 (D-S3-33..48), owner drive check 2026-12-20.

### S4 - Saturn port (Milestone 4)                          [~] S4-9 open
Task doc docs/tasks/S4_saturn_port.md, decisions memory/decisions/s4.md.
S4-1..S4-8 done in Ymir (2026-12-20): same engine as the PC, bit-identical
race hashes, VDP1 road/cars/scenery, VDP2 sky and HUD. Since then the disc
runs at 352x240 (D-S5-34) and the race physics runs on the second SH-2
(D-S5-33). Open: S4-9 real hardware through the owner's SAROO; PAL.
### S5 - Racing features (Milestone 5)                      [~] in progress
Task doc docs/tasks/S5_racing_features.md, decisions memory/decisions/s5.md
and the per-feature files listed in memory/DECISIONS.md.
Done (PC and Saturn): six-car races with line-following opponents, contact,
grid and countdown (S5-1..5); off-road ground physics (S5-7); three
circuits: test circuit, off-road figure 8 (S5-8), Sidewinder arena (D-SW);
pre-race menus, three car shapes with flat shading, road marks on asphalt
and off-road, five camera views, Saturn race HUD.
Open: S5-6 tuning settings, audio, race modes (D-S5-12), the bump system
(D-S5-25), figure 8 at the six-car start is at the Saturn's limit.
### S6 - 32X feasibility (Milestone 6)                      [ ] not started

## Future ideas (unscoped)
Ideas the owner wants to explore some day. Not milestones: no tasks, no
dates, no commitments. Each needs its own decision pass before any work.

- Top-down racing game on the VRX base (owner, 2026-12-20). Reuse the
  engine being built (fixed-point sim, vehicle physics, track format) for a
  racer seen from above. Camera in the spirit of Super Woden GP or Super
  Off Road on the SNES. Open: asphalt circuits or off-road (not decided).
  Related: D-S5-12 (one game with two modes, or two games on this base).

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
- 2026-12-08 (S2a done): S2 split into S2a-S2e (docs/tasks/S2_vehicle_sim.md).
  S2a decisions: (1) Fidelity: full 6DOF rigid body with diagonal inertia
  about the CoM; spec 8.1 lists only yaw_inertia, so pitch_inertia/roll_inertia
  were added to the state (kg m^2, Q16.16); placeholder box-model values
  1800/2000/550 (pitch/yaw/roll), non-zero by construction (vrx_sim_reset),
  refined in S2b. (2) Scheme: semi-implicit Euler in two phases - velocities
  from the pre-update force/moment, then positions/rotations from the updated
  velocities; the S1c no-reverse vz clamp is kept between the phases so the
  straight-line path stays bit-identical to S1c (clamp retired in S2d).
  (3) Moment: power-consistent generator form for the project's left-handed
  rotations, M = (Fy*rz-Fz*ry, Fx*rz-Fz*rx, Fx*ry-Fy*rx); this is NOT
  fx_vec3_cross(r,F) - the left-handed cross agrees on pitch/roll but is
  sign-flipped about yaw (verified against the fx_mat3 generators and five
  hand cases; relation M = (cross.x, -cross.y, cross.z) pinned by a test).
  Products in int64 (Q32.32) through fx32_from_q32: single rounding.
  (4) Rotation update: alpha = M/I per axis; omega rad/s -> turn-unit deltas
  via fx32_mul(omega,dt) then fx32_div(theta,VRX_2PI) (the div's <<16 cancels
  the <<16 in VRX_2PI), added to the uint16 angle so fx_turn wraps;
  yaw<-omega_y, pitch<-omega_x, roll<-omega_z, no Euler-rate coupling (exact
  only for small angles - revisit if S2b suspension produces large angles).
  (5) Code layout: physics in engine/physics/ (spec 13); harness stays in
  engine/core/. (6) External test force: stored in vrx_sim_state
  (ext_force_world + body-frame offset) with a setter, NOT in vrx_sim_input,
  so vrx_sim_step stays a pure function of (state, input) and S1c input
  construction is untouched; offset transformed body->world each step. Also
  documents the swinging-door effect: a world-fixed force at a body offset
  only stays one-signed while |yaw| < 90 deg - sustained cornering needs a
  heading-following force (tests/demo do this; tyres arrive in S2c).
  (7) PC demo driver extended to 15 s: 6 s throttle, brake to rest, then a
  3 s cornering preview so the VRX_FP_CHECK_OVERFLOW build exercises the
  moment/rotation path too. Range limits and the full derivation are in
  docs/physics.md; verified no sticky-flag saturation anywhere and a clean
  overflow-build demo run.
- 2026-12-15 (M2 exit): Milestone 2 declared exited - S2 closed
  (D-S2e-5, owner-approved). Exit evidence: tests/test_scenarios.c
  accelerate/brake/corner/slide (deterministic, no fx32 saturation),
  ctest green (9 suites / 70 tests / 160708 checks), spec 8.5 handling
  balance characterized + pinned (K ~ +0.00095 rad/(m/s^2), near-neutral,
  speed-stable). Full S2b-S2e decision detail: memory/decisions/ (index: memory/DECISIONS.md)
  (D-S2b-* through D-S2e-5); task-doc + ROADMAP records reconciled at
  close (S2a stale heading, S2c/S2d boxes, S2e dispositions). Deferred
  to S3: spec 14 debug view (D-S2e-4), per-surface mu, track. Backlog:
  steering rack (D-S2d-7), full D-S2d-9 battery, balance-retune
  candidate (only if a later milestone wants stronger tuning), runtime
  setup params.
- 2026-12-16 (S3 kickoff): S3 split into S3a-S3d; decision pass recorded
  (memory/decisions/s3.md D-S3-1..7). Proposal 1 owner-approved: CPU
  software renderer on small3dlib (CC0, single header, C99, 32-bit
  integer math, pixel-callback output; Windows among tested platforms);
  Vulkan rejected (no VulkanSDK here, experimental sokol Vulkan backend,
  hides the CPU-side Saturn pipeline). SDL2 present layer via CMake
  FetchContent; renderer interface engine/graphics/vrx_render.h reading
  sim state read-only; portable headless render core + smoke test
  (suite 10); fixed 640x480 internal buffer; explicit pipeline stages +
  per-stage CPU timing (threading out of S3); Windows-first present
  guard. Task doc docs/tasks/S3_pc_renderer.md.
- 2026-12-18 (S3a done): S3a renderer foundation COMPLETE, owner-
  verified. Present-step display scrambling fixed (D-S3-11, commit
  8e8b7da): SDL_PIXELFORMAT_RGB888 is an XRGB8888 alias (4 bytes/px,
  SDL_pixels.h:253-256) while the framebuffer is 3 bytes/px - present
  now expands RGB->RGBA into a static staging buffer (texture
  SDL_PIXELFORMAT_RGBA32). Keyboard drive owner-confirmed (car
  accelerates on W; agent session cannot inject synthetic keys -
  0/800 GetAsyncKeyState sightings via keybd_event + SendInput,
  session isolation - so the owner ran the check). Linux cross-build
  green after tests/test_physics.c got its missing <stdlib.h> for
  abs() (commit 4998a4a; found by the new zig -target
  x86_64-linux-gnu cross-build). ctest green, suite 10 registered;
  frozen S2c/S2d physics untouched. Next: S3b track generation -
  decision pass first (track format v1 field set, spline type,
  collision approach; docs/track_format.md stub -> write now).
- 2026-12-20 (S5 scope): owner decisions recorded as D-S5-1..12; spec
  sections 8.5, 9, 10, 15 and 17 edited in place. Supersedes one clause of
  D-S3-12: exported track files are big-endian, not little-endian (the
  Saturn's SH-2 is big-endian). The steering rack (D-S2d-7) moves from the
  backlog into S5. The frozen tyres (D-S2c-6) stay: tuning level 3 equals
  them.
- 2026-12-20 (S4-1..8 done): Saturn build with YAUL in WSL2; the shared
  engine runs bit-identically on the SH-2; own VDP1 quad backend, VDP2 HUD.
  Real hardware (S4-9) is the owner's.
- 2026-12-20/21 (Saturn speed): six cars made the Saturn late; the
  nearest-segment search was made faster with identical results (D-S5-27,
  29), the race physics moved to the second SH-2 (D-S5-33, one picture more
  input delay), the screen went to 352x240, which also raises the CPU clock
  (D-S5-34). Four cars stay a fallback the owner has not used (D-S5-31).
- 2026-12-21 (S5 so far): Sidewinder arena circuit with terrain features,
  mud and a bump stop on relief (D-SW-1..8); road marks on the off-road
  circuits (D-OFFM-1..3); small3dlib sums widened to 64 bits after a PC
  crash on the Sidewinder's jumps (D-SW-9). Merging to main runs no tests
  unless the owner asks (D-HUD-2).
