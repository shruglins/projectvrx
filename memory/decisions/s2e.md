## D-S2e-1 - S2e-a keyboard PC driver: design + live verification (2026-12-14 21:57)

Decision: implement S2e lean item (a) driver-side only - zero engine
changes, so the frozen S2c/S2d physics (tyre solve, fx_req interface,
drivetrain) carry zero regression risk. The engine telemetry formatter
stays pure (no I/O in the library); the driver appends gear/rpm to its
line. Commit d462914.

Design:
- Controls: W/Up throttle, S/Down brake, A/D or Left/Right steer, R reset,
  Esc/Q quit (POSIX: Q only - ESC is the arrow-sequence escape prefix).
- Windows backend: GetAsyncKeyState polling (exact held semantics, no
  event loop). POSIX backend: termios raw mode + non-blocking reads with a
  700 ms hold timeout (KEY_HOLD_MS) - terminals report presses and
  auto-repeat but never releases.
- Steering: STEER_LOCK = 2048 turn units (~±11.25 deg front) as a
  driver-feel constant; the engine passes steering through unclamped
  (rate-limited rack deferred to S2d-2, D-S2d-7).
- Telemetry: engine formatter line + " gear=%d rpm=%d" appended, dumped at
  10 Hz (TELEMETRY_EVERY 6 ticks). Full spec 14 debug view (forces, slip,
  normal loads) deferred to a later S2e item.
- S1c scripted-demo constants and the S2a cornering-force preview removed
  (superseded by keyboard control).

Verification (2026-12-14 21:50-21:57):
- Build clean with -Wall -Wextra -Werror on both branches (Windows native
  via zig-cc; linux cross via zig cc -target x86_64-linux-gnu; note:
  `zig cc -fsyntax-only` cross-compiles hit a cache rename quirk - compile
  to a real .o instead). ctest 1/1 green after the change.
- Live drive test (SendInput key holds, 2026-12-14 ~21:52): idle gear=1
  rpm=800 (idle floor correct; ride height pos_y=0.452); W held 4 s ->
  20.7 m/s with 1->2 upshift at ~16.6 m/s (matches the D-S2d-4 5500 rpm
  shift speeds); D held 2 s -> right turn, pos_x 0->19 m, speed bleeding
  20.7->12.4 m/s (steer scrub, no throttle); Q -> clean exit
  "quit: 831 ticks (13859 ms wall)".
- Follow-up candidate: the `vrx` exe CMake target has no warning flags
  (only vrx_core/vrx_tests do); strictness was verified by manual zig-cc
  compile. Adding -Wall -Wextra -Werror to the target is cheap follow-up.

## S2e decision pass (2026-12-14 22:16)

No-code DECIDE pass for S2e lean item (b) (scenario tests + handling
balance, Milestone 2 exit) per PROTOCOL v5, settling the three task-doc
DECIDE candidates (scenario definitions; handling-balance targets; debug
telemetry-view layout) in one go. Pre-decision audit: tree green (11
suites / 155908 checks, 5a81712); steering is pass-through
(vrx_sim.c:96,138 - the D-S2d-7 rack is deferred, so scenario steer
values must stay in the validated range, <= ~1024 tu); slip angle, tyre
forces and normal loads are per-step locals in vrx_sim_step (D-S2b-7a:
load stays local), NOT state fields - a full spec 14 view needs new
engine plumbing; existing system tests (test_vehicle.c / test_physics.c)
already pin the straight-line / launch / gear / brake-hold bands the
scenarios build on. S2c/S2d stay frozen (D-S2c-6, D-S2d-10, session
instruction): no retune, no engine change in this slice.

## D-S2e-2 - scenario definitions: four M2-exit scenarios + one balance test, new tests/test_scenarios.c (2026-12-14 22:16)

Decision: the Milestone 2 exit scenarios are deterministic sim-level
tests in the existing ctest runner - a new suite file
tests/test_scenarios.c (suite "scenarios", registered in test_main.c),
zero engine code, state-only observables (vrx_vehicle_state: velocity,
angular_velocity, position, wheel_speed, gear, engine_rpm,
suspension_length; slip/forces/loads are not exposed - D-S2e-4). Every
scenario: vrx_fx32_clear_flag() before the run, !vrx_fx32_saturated()
at the end (existing convention), pins recorded as measured values +
date (test-ownership rule: measure first, then pin; no hand-computed
expectations). File-local static helpers (speed_mps/gear_of-style),
matching the self-contained suite style.

1. scenario_accelerate: full throttle from rest, 10 s (600 ticks).
   Pins: speed strictly increasing; final speed + distance bands
   (probe-measured; the 6 s 27.03 m/s / 89.8 m bands stay pinned by
   straight_line_invariants_unchanged); gear sane (>= 3 by 10 s, never
   > 4 - D-S2d-4); no saturation. The longer-horizon M2-exit record
   complementing launch_from_rest / gear_progression_under_throttle.
2. scenario_brake: accelerate 6 s (the pinned ~27 m/s cruise), then
   full brake to a stop within a bounded tick budget. Pins: speed
   non-increasing; deceleration band (measured; ~8-9 m/s^2 per
   D-S2d-5); stop time + distance bands (measured); at rest vz == 0
   exactly + position frozen (brake hold, D-S2d-5); rear wheel_speed
   approaching 0 while the car still moves (rear-lock tendency,
   wheel_speed[2]/[3] vs velocity[2] - straight braking keeps the body
   aligned so vz is the longitudinal speed); no saturation.
3. scenario_corner: steady-state cornering - the "corner" half of the
   exit. Entry at a moderate probe-measured speed (~3 s throttle),
   steering 1024 tu (~5.6 deg front, inside the D-S2c-6 validated
   range), throttle 0. Pins: corner established and held - yaw rate
   reaches a measured steady band and stays (inter-tick variation
   bounded); ay = |v|*wy in the measured band; path curves consistently
   one way (pos_x monotone in sign, |pos_x| beyond a measured bound);
   no saturation.
4. scenario_slide: the slide is inducible - the "slide" half of the
   exit. Recipe = D-S2c-6's validated limit behaviour: moderate entry
   speed + steering 740 tu + full throttle; the probe also tries the
   brake-into-corner variant and the test keeps whichever recipe is
   more robust (recorded in the test comment). Pins: slide is real -
   yaw rate diverges past the steady-corner band (and/or |vy| grows
   past a measured bound, and/or speed scrubs down past a measured
   bound); state stays finite through the bounded window (speed,
   attitude and position bounded - fx32 cannot NaN but can saturate);
   no saturation; one memcmp determinism check (two identical runs -
   the most chaotic scenario earns the extra check; suite-level
   determinism is already covered by determinism_bit_identical +
   system_determinism_mixed_inputs).
5. handling_balance_steady_state: the handling-balance deliverable
   (D-S2e-3): two steady-corner runs at different entry speeds with
   the same steer; measured ay/radius per speed; the understeer
   gradient derived in a dated comment; measured ay/radius bands
   pinned; the balance characterization (D-S2e-3 findings) documented
   in the test comment + docs/physics.md.

Slice plan (PROTOCOL v5 - green in one context window): S2e-b-1 =
(1) one probe program tools/probe_s2e.c (scratch, deleted after use;
exploration budget: a single program covering 10 s accel, brake from
27 m/s, corner at two speeds, both slide recipes, launch wheelspin
check - wheel_speed vs vz per wheel), (2) tests/test_scenarios.c
written against the measured values, build + ctest green with dated
pins, (3) docs fold-in (docs/physics.md scenario/balance section +
docs/sim_harness.md, per the D-S2d-10 backlog), (4) memory +
checkpoint + commit. WIP commits slice-named if interrupted.

## D-S2e-3 - handling balance: characterize + pin + document, no retune; spec 8.5 scoped to what the lean machinery can demonstrate (2026-12-14 22:16)

Decision: the S2e-b handling-balance work is characterization, not
tuning. Deliverables = measured bands pinned with dates (the
handling_balance test), a documented characterization in
docs/physics.md, and the scenario tests proving accelerate/brake/
corner/slide. Static predictions from the landed decisions - to be
VERIFIED by probe, never pinned as assumptions: mild static understeer
(front 53% load share, equal per-wheel C_alpha -> K ~ +0.009
rad/(m/s^2) class; D-S2c-6's skidpad fit suggests a near-neutral
effective gradient - measure, don't assume); steady-corner friction
limits reached front/rear near-simultaneously (demand split b/L =
0.529 equals the front load share); power-on = front saturation =
understeer push: the 53/47 front-biased torque split (D-S2d-3) plus
nose-up load transfer (drive force at ground level, D-S2b-7c) unload
the front - rear lateral capacity (~10 m/s^2 ay) always exceeds front
(~1-6 m/s^2 depending on throttle), so power oversteer is UNREACHABLE
without retuning the frozen D-S2d-3 split; launch: front per-wheel
fx_req ~2315 N vs ~2344 N dynamic front budget per wheel - the front
brackets the friction circle (mild front wheelspin possible; the probe
measures wheel_speed vs vz per wheel); braking: rear approaches lock
first (already documented, D-S2d-5).

Spec 8.5 scope for M2. ROADMAP:73-74's "handling characteristics of
spec 8.5 demonstrable" is read as characterized + pinned + documented
(not every 8.5 bullet demonstrated), consistent with the task-doc exit
criterion (accelerate/brake/corner/slide + deterministic + no fx32
saturation + ctest green):
- Accel/brake weight transfer: demonstrated + pinned (system_weight_
  transfer; the brake scenario adds the hold behaviour).
- Understeer entering too quickly: demonstrated via the balance test
  (measured gradient) + the limit behaviour in scenario_slide.
- Power oversteer: NOT inducible with the frozen front-biased split -
  scoped out with rationale (retuning D-S2d-3 is out of this slice's
  scope; a rear-biased split or torque vectoring is a post-M2 balance
  candidate, backlog).
- Wheelspin under acceleration: only in the limited form the probe
  measures (front bracketing the friction circle at launch); full
  wheelspin needs low-mu surfaces (out of scope, below).
- Reduced grip on grass/low-mu surfaces: out of scope - per-surface mu
  is surface/track work (D-S2c-3 deferred per-surface mu to S2e
  scenarios; lean S2e-b has no surface variation; flat ground only
  until the S3 track).
- Suspension response over uneven track: out of scope - needs track
  geometry (S3).
- Configurable handling via setup parameters: out of scope - the
  constants are already compile-time configurable; runtime setup is a
  post-M2 feature.

Rationale: every M2-exit element is achievable with the frozen physics
(D-S2c-6 validated the envelope behaviour - the limit spin is
physically correct); retuning for the remaining 8.5 bullets would
invalidate the re-pinned bands (test-ownership rule) for effects M2's
exit does not require. Deferred items recorded in the backlog.

## D-S2e-4 - full spec 14 debug telemetry view: deferred to S3 (backlog); the D-S2e-1 telemetry line stays the only telemetry (2026-12-14 22:16)

Decision: defer the full spec 14 debug view (per-tyre slip angle +
longitudinal slip, tyre force estimates, normal loads, physics update
time) to S3, alongside the renderer/HUD. The driver telemetry line
(speed + gear + rpm, D-S2e-1) remains the only telemetry until then.
Rationale: (1) M2's exit does not require it - spec 15 M2 is "a car can
accelerate, brake, corner and slide"; the debug view is a spec 14
Prototype 01 (M3) item; (2) it needs engine plumbing - slip/forces/
loads are per-step locals (D-S2b-7a), so exposing them changes the
frozen engine and re-introduces the regression risk the zero-engine-
change lean pattern (D-S2e-1) avoids; (3) the scenario tests only need
state-only observables (D-S2e-2); (4) physics-update/render frame time
are renderer-adjacent (M3). Backlog: full debug view + HUD with the S3
renderer; state-field vs telemetry-API exposure decided then in its own
decision pass.

Backlog additions from this pass: power-oversteer/balance retune pass
(rear-biased split or torque vectoring candidate); per-surface mu +
grass (S3 track); suspension/uneven-track response (S3); runtime setup
parameters (post-M2); full spec 14 debug view (S3, D-S2e-4).

## D-S2e-5 - M2 exit declared; S2 closed; records reconciled (2026-12-15 21:58)

Decision (owner-approved, session 9): Milestone 2 is exited; S2 (S2a-S2e)
closed. Exit criterion verified met before the declaration: accelerate,
brake, corner and slide demonstrated by tests/test_scenarios.c (b72d885)
- deterministic (memcmp in scenario_slide + suite-level determinism
tests), no fx32 saturation (sticky-flag checks in every scenario), ctest
green (9 suites / 70 tests / 160708 checks, 0 failures, re-verified at
close 2026-12-15 21:58). Spec 8.5 handling balance characterized +
pinned per D-S2e-3 (K ~ +0.00095 rad/(m/s^2), near-neutral,
speed-stable). PC drive/steer environment = S2e-a keyboard driver
(d462914, live drive test verified).

Dispositions carried forward (unchanged, recorded here for the milestone
record): full spec 14 debug view -> S3 (D-S2e-4); steering rack (D-S2d-7)
+ full D-S2d-9 battery -> backlog (D-S2d-10); per-surface mu -> S3 track
(D-S2e-3); balance retune candidate only if a later milestone wants it
(D-S2e-3); runtime setup params -> post-M2.

Record reconciliation done at close (companion edits in the same commit
pair): docs/tasks/S2_vehicle_sim.md - S2a heading ticked (was stale
"[ ] (this session)"); S2b follow-up boxes ticked (landed D-S2b-6/7a);
S2c boxes ticked + status note (implemented D-S2c-3, validated + frozen
D-S2c-6; per-surface mu deferred); S2d feature boxes ticked
(D-S2d-1..8, 876597c) + [x] with backlog note; S2e PC-integration +
spec 8.5 boxes ticked, spec 14 box left open as deferred-to-S3; M2 EXIT
line added at the top. ROADMAP.md - S2/S2c/S2d/S2e -> [x] with status
notes; decision-log entry appended. Note: the previous CURRENT_STATE
claim "no ROADMAP.md exists" was stale - ROADMAP.md exists and is the
subproject map; corrected in this close.

Rationale: every M2-exit element was mechanically met and independently
re-verified at close (build + ctest + per-suite counts); the only open
S2e items were the spec 14 view (explicitly deferred by D-S2e-4) and
backlog refinements that M2's exit does not require. Owner confirmed
close in session 9 (2026-12-15). Next: S3 kickoff (task doc + decision
pass).

