# DECISIONS - Project VRX (live log, append-only)

Format: D-<id> | date | decision | rationale. At milestone end, curate durable
items into the ROADMAP.md decision log. Earlier decisions live in ROADMAP.md
(S0-S2a) and docs/physics.md - do not re-litigate them here.

## Meta

- D-MEM-1 | 2026-12-08 | Adopt the persistent working memory protocol
  (memory/PROTOCOL.md): CURRENT_STATE.md overwritten in place, DECISIONS.md
  append-only, checkpoints per milestone, verify-before-resume on every
  session start, WIP commits as the content ground truth.
  Rationale: S2b exhausted a session's context mid-task; the repo was left
  dirty with no record of intent. memory/ is committed to git on purpose.
- D-MEM-2 | 2026-12-08 22:03 | Protocol v2: (a) numeric context backstop -
  start the handoff write at ~70% reported usage, 80% hard deadline (no code
  edits after it); when usage is not visible, event-based triggers stay
  primary and percentages are never guessed; (b) the last action of a session
  is updating the "Handoff prompt" section of CURRENT_STATE.md and committing
  memory/; (c) memory timestamps use "YYYY-MM-DD HH:MM" taken from the shell
  (never fabricated); checkpoint filenames include HHMM. Rationale: v1 was
  proven in a fresh session; user reported same-day multi-session ambiguity.
  75% judged slightly late - compaction + final ops need headroom, hence
  70/80 two-stage.
- D-MEM-3 | 2026-12-09 23:20 | Protocol v3 context detection: the
  get_context_status tool (patched into the local Unsloth Studio backend
  2026-12-09; backup llama_cpp.py.bak-20261209; re-apply script
  patch_context_tool.py, untracked) is the primary usage source - call it at
  session start and before long operations, and record its context_limit in
  CURRENT_STATE.md once measured. When the tool is unavailable or errors, the
  v2 event-based triggers stay primary and percentages are never guessed.
  Soft threshold 70% -> 65% (owner instruction); 80% hard deadline unchanged.
  Thresholds remain percentages, not absolute token counts. Rationale: the
  model cannot self-measure without the tool (an env probe found no harness
  metadata in the shell), the tool needs a Studio restart to go live, and an
  absolute stop point (e.g. "65k tokens") is ~99% of a 65536 limit - far too
  late; percentages survive model/n_ctx changes.
- D-MEM-4 | 2026-12-10 00:54 | Protocol v4 context detection: primary source
  is `python tools/check_context.py` - it queries the local llama-server
  `GET /slots` (Bearer key from gitignored `.api_key` at the repo root;
  unsloth-studio regenerates the key under %USERPROFILE%\.unsloth\studio\auth\
  - update .api_key if it changes) and reports n_ctx / n_prompt_tokens /
  usage percent plus 65/80 threshold hints. The get_context_status tool is
  demoted to unused: despite the 2026-12-09 Studio patch it errors with
  "llama-server could not render the chat template". Event-based fallback
  and thresholds unchanged. Rationale: the tool is broken end-to-end, while
  /slots is the server's own live accounting - no Studio internals to patch,
  verified working against the owner's manual measurement (ContextLimit
  113152; 12914 used / 11.41% at switch time). Caveat: n_prompt_tokens is
  the current prompt only - keep reserving headroom for the reply and tool
  results; on multi-slot servers the script picks the slot with the most
  prompt tokens.

## S2b (provisional values confirmed 2026-12-08, tests green - see D-S2b-5)

- D-S2b-1 | 2026-12-08 | Geometry constants: track half-width 0.75 m,
  front axle +1.20 m, rear axle -1.35 m, mount 0.20 m below CoM, static CoM
  height 0.45 m, ground plane y = 0 (flat until S2e). Wheel order 0=FL, 1=FR,
  2=RL, 3=RR. Rationale: single placeholder car spec, documented in
  docs/physics.md; body frame +X right, +Y up, +Z fwd.
- D-S2b-2 | 2026-12-08 | Suspension model: Fs = k*compression + c*rate with
  k = 30000 N/m (near the Q16.16 cap of 32767.99 - the format limits k),
  c = 2700 N s/m (zeta ~ 0.45, f ~ 1.6 Hz per corner), free length 0.35 m,
  travel [0.10, 0.40] m, per-wheel load clamp 30000 N. Load computed with
  int64 (Q32.32) intermediates and a single fx32_from_q32 rounding so the
  path can never saturate. Rationale: spec 8.3; fixed-point tolerance budget
  in docs/fixed_point.md; TOL_LOAD = 200 load units in tests/test_suspension.c.
- D-S2b-3 | 2026-12-08 | Wheel solve semantics: ray/plane intersection of the
  body down axis with y = ground_y on the PRE-UPDATE state; hard-clamped to
  travel; airborne (raw length > SUS_MAX or mount below ground) =>
  length = SUS_MAX (droop case), load = 0, in_contact = 0. Contact forces act
  along the body up axis at the contact offset, summed with the S2a generator
  moment form (NOT fx_vec3_cross). Damper rate uses vrx_phys_point_velocity,
  the velocity dual of vrx_phys_moment satisfying the power identity
  F*(vp-v) = M*omega exactly. Rationale: consistency with S2a conventions
  (docs/physics.md); double-precision mirror ref_wheel_solve in tests/fp_ref.c.
- D-S2b-4 | 2026-12-08 | Static lever-rule equilibrium (vrx_phys_suspension_static)
  is used by vrx_sim_reset to place the car at ride height with near-zero
  start-up transient. Rationale: avoids a drop/settle transient polluting
  early S2c determinism checks. (Implementation in vrx_sim.c still pending.)

- D-S2b-6 | 2026-12-09 21:19 | Sim-level wiring, reset placement: vrx_sim_reset places
  the car at the full static lever-rule equilibrium attitude - static lengths
  from vrx_phys_suspension_static, equilibrium pitch from
  tan(p) = (L_f - L_r)/(WB_FRONT + WB_REAR) (front sits lower: front axle
  carries more), CoM height h = cos(p)*(L_f + MOUNT_DROP) - WB_FRONT*sin(p),
  and the static lengths recorded into vehicle.suspension_length[] (the spec
  8.1 field). Rationale: implements D-S2b-4 faithfully - zero start-up
  transient, state self-consistent from tick 0, system tests can pin the
  equilibrium tightly. Known residuals (accepted, documented in
  docs/physics.md): the suspension axis is not vertical at equilibrium, so
  (a) a ~53 N rearward force mg*sin(p) remains, held by the placeholder
  no-reverse clamp until S2d, and (b) a ~11 N*m tilted-force moment shifts
  the true equilibrium by <= ~3 turn units of pitch, absorbed in the first
  steps. Small-angle note: the pitch angle uses tan(p) in place of p
  (|p| ~ 0.005 rad, cubic error ~3e-8 rad).
- D-S2b-7 | 2026-12-09 21:19 | Sim-level wiring, step + state plumbing:
  (a) per-wheel suspension LENGTH lives in vrx_vehicle_state.suspension_length[]
  (spec 8.1), written every step from the pre-update solve; per-wheel LOAD
  stays a per-step local (no new state field) - S2c tyre forces consume the
  same solve inside the step. (b) Gravity (VRX_PHYS_GRAVITY) added as a pure
  -Y CoM force. (c) Placeholder thrust/brake/drag kept along world +Z but
  applied at ground level r = (0, -CG_HEIGHT, 0) so M.x = F_z*CG_HEIGHT:
  thrust -> nose-up, brake -> nose-down (weight transfer through the
  suspension; the S2b exit demo). S2d replaces all of it with drivetrain +
  tyre contact-patch forces. (d) Range note: four wheels simultaneously at
  the 30000 N LOAD_MAX clamp (extreme landing) would push the summed force
  past the fx32 +/-32768 range - outside S2b test scope, flagged for S2c/S2d.

- D-S2b-4 | 2026-12-08 | (provisional - confirm when tests go green) All
  four failing S2b tests root-caused as TEST bugs via scratch probe
  debug_s2b.c; engine/physics/vrx_physics.c is correct and must not change:
  (a) S2b tests pass raw 16-bit turn counts to fp_ref Euler/trig, which take
  turns (1.0 = full turn; S1b divides by 65536.0), so the ref rotation
  degenerates to ~identity for integer inputs; (b) the 85-deg roll setup is
  double-scaled through ref_to_fx, giving -80 deg; (c) hand_calc expectations
  are inconsistent with its own 3-wheel setup (engine +750/0/+2250 N*m is the
  correct hand calc); (d) the extreme test's ref force has the same raw-turn
  bug and its |up.y| expectation needs re-checking at pitch = 120 deg.
  Rationale: probe outputs match independent hand calculations for the
  engine, and ref_wheel_solve mirrors the engine formula line-for-line
  (tests/fp_ref.c 157-206). Fix tests, not engine. Details: CURRENT_STATE.md
  Diagnosis section.
- D-S2b-5 | 2026-12-08 23:35 | D-S2b-4 CONFIRMED by independent re-verification
  before applying any fix (protocol: verify, don't trust the record blindly).
  Throwaway probe (probe_verify.c; deleted after) reproduced all four failure
  signatures exactly: raw-turn refs -> 38 load fails / 13186 N max err, 0 fails
  and 0.99 N max err with /65536.0; roll 50972 (-80 deg) -> L_raw = -1.86 ->
  SUS_MIN at :262 while 15473 (85 deg) -> down.y = -0.087 -> SUS_MAX; 3-wheel
  engine moment (+750, 0, +2250) N*m = exact hand calc (M.x = r.z*F via
  vrx_phys_moment, M.z = -r.x*F); extreme-test engine-vs-ref force diff
  (11176, 29510, 13589) N raw -> (0.0, 0.1, 0.1) N scaled, |F| = 20000.0 N.
  Fixes 1-4 applied to tests/test_suspension.c ONLY; vrx_physics.c untouched;
  8/8 green, suite 58 tests, ctest 1/1, ROADMAP S2b [x] (commit d298ccc).
  Resolutions recorded here: (a) the :500 "vertical force dominates" check is
  unsatisfiable at pitch = 120 deg (up.y = -0.4755 -> |force.y| = 9510 N <
  15000) - replaced with the attitude-independent invariant |F| = sum of
  loads (all forces act along one unit up axis); a threshold tweak was
  rejected as brittle. (b) TOL_LOAD = 200.0 is NEWTONS (both sides of
  CHK_NEAR_D are N; the header comment "1/65536 N" was wrong and is fixed).
  (c) ROADMAP [x] is scoped to unit level per the owner's instruction; the
  sim-level wiring (reset ride height + step forces = the weight-transfer
  exit demo) is carried as the first follow-up action, noted in the ROADMAP
  and task-doc status notes. Rationale: engine correctness was demonstrated
  by probe + hand calc before touching tests, so the fixes could not mask an
  engine bug.

## D-S2b-8 - damper compression rate: vertical projection, not full dot (2026-12-09 21:55)

During S2b sim wiring, the probe showed the car riding ~28 mm high under
acceleration and settling ~25 mm low at 63 m/s - a speed- and pitch-dependent
ride-height artifact. Root cause: vrx_phys_wheel_solve computed the damper
compression rate as v_mount . down_axis. On a static flat ground plane the
suspension length depends only on the mount height (L = -M_y/axis_y); the ray
contact point SLIDES along the ground as the car moves, and that sliding
leaks into the dot product as v_z * sin(pitch) (~745 N/wheel at 63 m/s, 0.25 deg
pitch - bigger than the weight-transfer loads themselves). Fix:
comp_rate = v_mount.y / down_axis.y (exact to first order; the d(axis_y)/dt
rotation term is ~2 mm/s at S2b pitch rates and is dropped). Level bodies are
unaffected (both formulas give -v_mount.y); tilted axes no longer see forward
speed. Forward creep at idle (mg*sin(pitch) horizontal force component) is a
separate artifact of body-axis forces with no tyre shear until S2c and remains
(drag-capped ~5 m/s). Rationale: the artifact defeated the S2b exit criteria
(weight transfer readable in loads/height); S2b engine code is in scope to
fix before the baseline is pinned.

## D-S2c-1 - suspension force direction: world-vertical, not body up axis (2026-12-10 23:01)

The S2b ray-solve suspension applies its load along the body up axis, which
is tilted by the static equilibrium pitch (~-47 turn units, nose down); the
residual horizontal component (~mg*sin|p| ~ 53 N forward at the static
attitude) is the documented idle creep (drag-capped ~5 m/s). Tyre shear was
the hoped-for fix, but analysis shows a free-rolling wheel cannot hold a
steady horizontal force with shear: at rolling equilibrium the slip-based
longitudinal force is ~0, so the 53 N keeps dragging the car (only wheel
lock, brake drag, or a static-friction stick band could hold it - all
machinery S2c should not add). Decision: apply the solved suspension load
along WORLD +Y at the contact offset instead of along the body up axis
(vrx_phys_suspension_forces). Rationale: the strut tilt is a ray-solve
simplification - a real multi-link suspension does not transmit that
horizontal component to the chassis this way - and world-vertical force is
the artifact's root fix. This resolves the CURRENT_STATE open question
("keep up-axis or switch to world-vertical when the tyre model lands").
Unchanged: the length/load solve, travel clamps, D-S2b-8 comp_rate, and the
lever-rule reset (the static attitude is now a cleaner equilibrium: the
~11 N*m tilted-moment residual also disappears). Known cost: the suspension
no longer tilts with the body - accepted, documented in docs/physics.md.

## D-S2c-2 - minimal steering lands in S2c (2026-12-10 23:01, owner)

S2c's exit criterion needs a steered car cornering, and slip angle is
meaningless without a wheel heading, so the front wheels (0=FL, 1=FR) are
steered about the body up axis by input->steering (turn units, + = right,
same convention as state.steering_angle). Wheel axes: fwd = R*Ry(steer)*
(0,0,1), lat = R*Ry(steer)*(1,0,0) (flat ground; ground normal = world +Y
until S2e). Full steering rack / column dynamics stay S2d.

## D-S2c-3 - tyre model: linear slip + slip-velocity longitudinal with
## implicit wheel-speed update (2026-12-10 23:01)

Per wheel (spec 8.2), on the PRE-UPDATE state:
- Patch velocity v_p = vrx_phys_point_velocity(v_com, omega, r_contact);
  v_long = v_p . fwd_axis, v_lat = v_p . lat_axis (wheel frame).
- Slip angle alpha = atan2(v_lat, |v_long|), turn units, unwrapped to
  (-32768, +32768); fx_atan2 LUT error <= 1 turn unit => Fy error <= ~4 N.
- Lateral force Fy = -C_alpha * alpha, C_alpha = 40000 N/rad placeholder
  (= 3.835 N per turn unit; Q16.16 raw 251327; product via int64 Q32.32).
- Longitudinal: slip velocity s = wheel_speed - v_long (m/s; wheel_speed is
  the spec 8.1 state field, + = forward rolling). Fx = clamp(C_x * s,
  +/- mu*Fz), C_x = 30000 N/(m/s) placeholder. Wheel speed integrated with
  a BACKWARDS-EULER update, s_new = (s + dt*K*Fx_req) / (1 + dt*K*C_x),
  K = r_w^2/I_w (r_w = 0.30 m, I_w = 1.2 kg m^2 placeholders): unconditionally
  stable for the stiff tyre mode (explicit Euler at 60 Hz would need
  C_x < ~1200 N/(m/s)), and s is self-bounded (|s| <= ~0.1 m/s at the
  placeholder brake split). Fx_req = per-wheel drive/brake request, the S2d
  interface: S2c sources it from the throttle/brake placeholders
  (throttle*THRUST/4 - brake*BRAKE/4 when moving); S2d replaces the source
  with drivetrain torque. The S1c ground-level thrust/brake APPLICATION is
  retired in S2c (same constants, same CG lever arm via r_contact.y);
  quadratic drag stays chassis-level; the no-reverse clamp stays until S2d.
- Friction circle: budget = mu * Fz per wheel (Fz = S2b solved load; airborne
  => Fz = 0 => no tyre force). Squared int64 comparison; the two forces are
  scaled proportionally (combined-slip simplification) by budget/hypot only
  when over budget (fx32_sqrt is a docs/fixed_point.md allowed op; 4 wheels
  x 60 Hz, saturation branch only - no LUT needed). mu = 1.0 placeholder,
  passed as a parameter (per-surface mu arrives with S2e scenarios).
- Force applied to the chassis at the contact patch along the wheel axes
  (fx_vec3 scale + add), moment via the S2a generator form.
Range safety: |Fy|, |Fx| pre-clamp products are computed in int64 and the
friction budget (mu*Fz <= 30 kN with the S2b load clamp) keeps every final
force inside fx32; the slip-velocity path is self-bounded (above).
DECIDE log: cornering stiffness 40 kN/rad; C_x 30 kN/(m/s); mu 1.0;
combined slip = proportional scaling; squared-comparison friction circle
with conditional sqrt.

## D-S2c-4 - axle-proportional drive/brake split (2026-12-10 ~23:01, reconstructed 2026-12-13)

RECONSTRUCTED ENTRY: vrx_sim.c:109 cites D-S2c-4 but the entry was never
written (interrupted session); content recovered from the code comment.

throttle*THRUST and brake*BRAKE split over the four contact patches in
proportion to the STATIC axle loads (lever rule): front share =
WB_REAR/(WB_FRONT+WB_REAR) ~ 0.529, rear = WB_FRONT/(WB_FRONT+WB_REAR)
~ 0.471 - the same 53/47 ratio as the static weight (front 6232 N / rear
5540 N). Rationale: an even 50/50 split would leave a yaw couple on the
off-centre CoM (front/rear contact levers 1.20/1.35 m); the static-load
split cancels that couple, so straight-line acceleration stays straight.
Brake only opposes motion (vz > 0); the no-reverse clamp stays until S2d.
S2d replaces both the source and the distribution with the drivetrain.
DECIDE log: split proportional to static axle loads; per-wheel half-shares.

## D-S2c-5 - low-speed tyre blend (2026-12-10 ~23:30, reconstructed 2026-12-13)

RECONSTRUCTED ENTRY: vrx_physics.c:372 and vrx_physics.h cite D-S2c-5 but
the entry was never written; content recovered from the code comments.

alpha = atan2(v_lat, |v_long|) is ill-conditioned as patch speed tends to
zero: ~1e-4 m/s state noise extrapolates to several degrees of alpha, and
the closed tyre/vehicle loop (Fy -> body motion -> patch velocity -> Fy)
overshoots within a tick: at V_LOW = 0.5 m/s a 2-tick limit cycle flips
vyaw/wz/vx sign every tick (measured). Fix: scale Fy by
min(1, |v_p| / VRX_PHYS_TYRE_V_LOW) BEFORE the friction circle, so tyre
forces vanish smoothly at zero patch speed; the full D-S2c-3 model applies
for |v_p| >= 2 m/s. A linear blend keeps the loop gain constant inside the
blend region (gain scales as blend/|v_long|); V_LOW = 2.0 m/s puts the
gain below 1 everywhere (measured ~0.6) and removes the oscillation.
alpha itself stays the raw atan2 value in the state (no blend on alpha).
DECIDE log: V_LOW = 2.0 m/s; blend scales Fy (not alpha); applied before
the friction circle. OPEN: no dedicated reproducing test yet (planned
microtask); existing tests pass with it landed.

## D-BASE-1 - baseline session A: keep S2c WIP, update 5 stale expectations, delete scratch probes (2026-12-13 21:27)

Session A (baseline, per the session-partition plan): one session, one
outcome - green-or-documented tree.

KEEP (committed slice-named, 93e8520):
- engine/physics/vrx_physics.{c,h}: fx_atan2 include fix (build), tyre
  sign fix (D-S2c-3: Fy = -C_alpha*alpha; the positive product was
  positive feedback - the tyre amplified the slide), low-speed blend
  (D-S2c-5). Completes the d9cbea3 WIP.
- tests/test_suspension.c: call sites for the D-S2c-1 suspension_forces
  signature (R parameter removed).

TRIAGE - all 5 red checks were invalidated expectations, no engine bug
(80 failed checks across 2 tests; suite green after update, 664c574):
1. test_vehicle.c input_clamping: "steering does not deflect" was an S1c
   placeholder; steering now steers the front wheels (measured: px=+0.35 m,
   yaw=+1288 turn units after 60 ticks). Check is now direction-only.
2. test_physics.c offcentre_force_yaws_car: monotonic yaw no longer holds -
   the tyre aligning moment balances the external moment (wy plateaus
   ~0.02 rad/s vs rigid-body 1.16); roll bound fixed to turn_signed
   (measured -7 tu). Bands marked for re-pin after S2c tuning.
3. test_physics.c offcentre_force_corners_car: rigid-body estimates
   replaced by measured tyre-limited values (cumulative yaw 1841 tu,
   wy 0.11 rad/s, px 1.28 m; roll -84 tu via turn_signed).
4. test_physics.c straight_line_invariants: |vy| bound 0.01 -> 0.02; S2c
   drive force acts along the wheel fwd axis, so pitch != 0 leaks a small
   vertical component (Fx*sin(pitch), ~128 N peak; |vy| peak 0.0134 m/s
   around tick 13, decaying).
5. test_physics.c near_range_limits: wy -2.82 rad/s (tyre-limited) vs
   rigid-body -4.9; vz check unchanged (passes).

DELETE: scratch probes after use (their headers said so): tools/
probe_s2c.c, probe_lowspeed.c, probe_straight_vx.c, probe_baseline_values.c,
fx32_spy.c. Findings recorded in test comments + D-S2c-4/5 + CURRENT_STATE.
patch_context_tool.py stays intentionally untracked (environment tool).

TEST OWNERSHIP + RIGOR (now PROTOCOL v5): the task that changes physics
owns updating the tests it invalidates in the same session; determinism +
fixed-point saturation tests stay (requirements); fp_ref exhaustive
verification goes on-demand; hand-computed expected values are debt when
physics changes - update with measured values + date, mark tunable bands
for re-pin.

SLICE PLAN (assessment 2026-12-13, partially overtaken by events): the
interrupted 2026-12-10 session implemented the S2c tyre model wholesale
(D-S2c-3 covers what the plan split into S2c-1/2/3). Remaining S2c work is
VALIDATION/TUNING, not implementation: steady-state cornering (skidpad)
test, low-speed blend reproducing test, idle-creep check (S2b leftover),
tyre-parameter retune + re-pin of the updated bands. See CURRENT_STATE.

## D-S2c-6 - S2c validation pass: C_alpha confirmed, blend test landed, idle creep resolved, tyre-force direction stays wheel-axis (2026-12-14 09:33)

Validation pass (CURRENT_STATE items 1-4). All four answered; no retune,
no engine change - S2c stays as landed. Throwaway probes tools/probe_val*.c
used, findings below, probes deleted after the memory commit (their headers
said DELETE AFTER USE; D-BASE-1 precedent).

1. SKIDPAD - C_alpha = 40 kN/rad is plausible, no retune; the 5 bands
   pinned in 664c574 stay. Full-throttle skidpad, steer = 740 tu (4.06 deg):
   linear region t = 0.5-2.5 s (|v| 3.2-13.1 m/s, ay 0.28-4.9 m/s^2,
   friction usage 0.05-0.15): measured ay = |v|*wy matches the steady-state
   bicycle prediction ay = delta/(L/v^2 + K) within 0.3-8.6%
   (ratios 0.997, 1.005, 1.028, 1.061, 1.086), radius steady 35-36 m.
   Measured sits slightly above the simple model, consistent with the model
   ignoring load transfer. Beyond t >= 3 s the friction circle / load
   transfer dominates (ratio 1.34 -> 5.6), the car spins at the limit and
   full throttle scrubs it to a stop - physically correct envelope
   behaviour, not a model error. Coasting skidpad (probe_val3, zero
   throttle in the corner) behaved the same way.

2. BLEND REPRODUCING TEST - landed: tests/test_physics.c
   tyre_low_speed_blend_scales_fy (commit 7e9991d), closes the D-S2c-5
   OPEN. Direct vrx_phys_tyre_solve coverage: identity attitude, wheel 0
   only contact, zero slip velocity (fx = 0, friction circle inert); all
   cases share slip ratio -0.1 so alpha is identical. Pins: blend linear
   in |v_p| below V_LOW (ratio 2.0 +/- 6%), cap at V_LOW (1.990x),
   identity above V_LOW (2 vs 5 m/s within 3 N), D-S2c-3 sign (Fy > 0
   against leftward slip), alpha = -1040 tu +/- 6, fx = 0 at zero slip,
   no saturation. Physics suite 11 tests; full ctest PASS.

3. IDLE CREEP (S2b leftover) - RESOLVED, keep. Zero input, 600 ticks
   (10 s): pos_z drift 0.000000 m, vz = 0, vy = 0.000183 m/s constant
   (negligible), attitude held (pitch 65489 tu equilibrium, roll 0).
   D-S2c-1 world-vertical suspension forces removed the ~53 N rearward
   strut-tilt force; no tyre-shear machinery needed. The old question
   ("does tyre shear resolve it?") is moot - the root fix already landed.

4. TYRE-FORCE DIRECTION - keep the wheel-axis application (D-S2c-2);
   the pitch-coupled vertical leak stays, documented, bounded. Measured
   (full-throttle straight 6 s): |vy| peak 0.0134 m/s at tick 13, decaying;
   final pitch 143 tu; saturated = 0. The leak is bounded (33% margin to
   the 0.02 m/s straight_line_invariants bound) and self-decaying, and the
   linear-region skidpad (item 1) matches the 2D in-plane bicycle model
   within ~9% - the wheel-axis approximation is validated where cornering
   accuracy matters. Ground-plane-constraining Fx/Fy is deferred to S2e,
   where the ground normal stops being world +Y (D-S2c-2 scoped exactly
   this). Changing the direction now would invalidate the 5 bands re-pinned
   two days ago (test-ownership rule) for a second-order effect. Rationale:
   the leak is not a bug but a small real coupling, absorbed by the
   suspension.

Known observations (not blockers): a full-throttle spin at the limit can
end in a rollover (probe_val2: pos_y -> -1.0); the state stays finite
through it (no NaN/explosion), and rollover/roll refinement belongs to S2e
with per-surface mu.

## S2d decision pass (2026-12-14 10:30)

No-code DECISION pass for S2d (drivetrain and steering, ROADMAP.md:128,
spec 8.4) per PROTOCOL v5. Pre-decision audit: no test references
VRX_SIM_MAX_THRUST/MAX_BRAKE by name (retiring them breaks no test at
compile time); platforms/pc/main.c is the only consumer outside the engine.
Tests that pin the current driving feel (re-pin list in D-S2d-9).
S2c is frozen: tyre parameters, blend, sign conventions, fx_req interface
semantics stay as landed (D-S2c-6).

## D-S2d-1 - drivetrain plugs into the existing fx_req force interface; vrx_phys_tyre_solve unchanged (2026-12-14)

Decision: S2d does not modify vrx_phys_tyre_solve or the fx_req interface.
The drivetrain computes per-wheel engine/brake torque requests and converts
them to contact-patch equivalent forces fx_req = T_wheel / r_w BEFORE
calling tyre_solve. The D-S2c-3 backwards-Euler wheel dynamics already treat
fx_req as the force driving a wheel of effective mass m_eff = I_w / r_w^2
= 13.33 kg (K = r_w^2 / I_w = 0.075 1/kg): m_eff * u_dot = fx_req - Fx with
Fx = C_x * s the reaction on the chassis. The torque-to-force conversion
lives in the new engine/physics/vrx_drivetrain module (outside the engine).
Rationale: the tyre solve and wheel dynamics are validated (D-S2c-6) and
the fx_req contract (D-S2c-3) already anticipates exactly this ("S2d
replaces the source with drivetrain torque" - the source, not the
interface). Zero engine change = zero regression risk to the skidpad bands
and the blend test. Wheel rotational inertia appears naturally as effective
mass: wheelspin, launch and brake lock emerge from the existing dynamics +
friction circle with no new state.
Range check: max drive fx_req per wheel = T_peak * ratio_1 / r_w / 2 =
250 * 10.5 / 0.3 / 2 = 4375 N (raw 2.87e8 < 2^31); max brake per wheel
3174 N; net |fx_req| <= 7549 N - all comfortably inside fx32.

## D-S2d-2 - engine torque curve: piecewise linear, 4 points, rpm clamped; no rev-limiter cut; no engine braking yet (2026-12-14)

Decision: curve points (rpm, N*m): (800, 150), (3500, 250), (5500, 250),
(6500, 170). Idle 800 rpm, redline 6500 rpm. Evaluation: clamp rpm to
[idle, redline], piecewise-linear interpolation (3 segments), throttle
scales torque linearly (throttle = 0 -> 0 N*m). Above redline: hold T(6500)
= 170 N*m (no rev-limiter torque cut). No engine braking - spec 8.4 lists
it under "later".
Rationale: spec 8.4 requires a curve; piecewise linear is fx32-safe (one
fx32_div per segment with constant nonzero denominators, one fx32_mul
each), needs no LUT, and the shape is a simcade placeholder: a 150 -> 250
N*m ramp up to the 3500 plateau, 250 plateau through the shift point
(5500), mild taper to 6500. Peak force 250 N*m * 10.5 (1st) / 0.3 =
8750 N total wheel force brackets the retired S1c placeholder thrust
(8000 N), keeping launch/accel feel in the validated range. All raw values
< 2^31 (250 N*m = 16384000; 6500 rpm = 425984000).

## D-S2d-3 - layout: AWD kept; front/rear torque split = static axle loads 53/47; open diff per axle (2026-12-14)

Decision: keep all-four-wheel drive (continuity with the S2c drive split).
Front/rear torque split proportional to the static axle loads: front 0.529,
rear 0.471 (the D-S2c-4 lever-rule split - same rationale: cancels the yaw
couple from the off-centre CoM during straight-line acceleration, keeping
the car straight without steering input). Differential approximation =
open: equal torque (hence equal fx_req at equal wheel radius) to both
wheels of an axle; wheel-speed difference is already free in the per-wheel
wheel_speed state. No torque vectoring / LSD / centre-diff control (spec
8.4 "later").
Rationale: the D-S2c-4 yaw-couple cancellation is validated (straight-line
tests stay straight); the static-load split is the same ratio, now applied
to torque instead of the placeholder force. An open diff is the minimal
model consistent with the existing per-wheel wheel_speed state; locked /
spooled diffs would add state and modes for no S2d exit requirement.

## D-S2d-4 - gearbox: 5-speed AT, ratios [3.0 2.0 1.5 1.0 0.75], final drive 3.5; upshift >= 5500, downshift <= 2000 rpm; instantaneous; kinematic rpm with idle floor (2026-12-14)

Decision: gear ratios fx32-exact: 3.0, 2.0, 1.5, 1.0, 0.75 (raw 196608,
131072, 98304, 65536, 49152); final drive 3.5 (229376). Total ratios
10.5, 7.0, 5.25, 3.5, 2.625. Gear state: new fx32 field vrx_vehicle_state.gear
(spec 8.1's struct is non-exhaustive; spec 8.4 requires gear state); reset
-> 1. Shift logic per tick: if rpm >= 5500 && gear < 5 -> gear + 1; elif
rpm <= 2000 && gear > 1 -> gear - 1 (at most one change per tick). Shifts
are instantaneous, no torque interruption, no shift duration (placeholder;
spec 8.4 "later" covers refinements). Engine rpm: kinematic from the mean
wheel speed, rpm = max(idle 800, v_mean / r_w * ratio_total * 60 / (2*pi));
no torque-converter slip model (the idle floor keeps the rpm display sane
at standstill; launch torque = curve(idle) * ratio). Throttle-plate torque,
not throttle-based shift scheduling.
Rationale: ratio steps are wide enough that hunting is impossible (after an
upshift at 5500: 1st->2nd lands at 3667 rpm > 2000; after a downshift at
2000: 4th->3rd lands at 2857 < 5500 - verified pairwise for all
transitions). Kinematic rpm is the minimal consistent choice (a converter
adds slip state for no exit requirement); wheelspin naturally shows up as
raised rpm. Shift speeds at 5500 rpm: 16.5 / 24.7 / 32.9 / 49.4 m/s.
Force equilibrium vs drag c = 2.0: 3rd gear equilibrium 46.8 m/s > 32.9
shift point -> upshifts; 4th gear equilibrium 38.2 m/s < 49.4 -> the car
settles at ~38 m/s (137 km/h) in 4th; 5th is effectively unreachable at
placeholder drag (documented; drag rework is the S2e aero pass). Top speed
is force-limited, not rpm-limited - M2 has no top-speed requirement.
Range: kinematic rpm at reachable states <= ~7000 (raw < 2^31); even an
extreme 1st-gear wheelspin at 30 m/s gives 10026 rpm - still inside fx32.

## D-S2d-5 - brake model: per-wheel brake force request opposing vz, zero below 0.25 m/s; static hold at rest replaces the retired clamp (2026-12-14)

Decision: brake capability 12000 N total (the value retired from
VRX_SIM_MAX_BRAKE, now a drivetrain constant), split front/rear 53/47
(D-S2d-3), per wheel x 1/2 (open diff). Request sign opposes vz; zero when
|vz| <= V_EPS_BRAKE = 0.25 m/s (per-tick speed change at max brake =
12000 / 1200 / 60 = 0.167 m/s - the epsilon brackets the overshoot).
Static hold: brake > 0 && |vz| <= V_EPS_BRAKE -> between the integration
phases set vz = 0 and wheel_speed[i] = 0 (wheels locked; models the
contact-patch static friction that holds the car on flat ground - no grade
until S2e, no reverse gear, D-S2c-1 exact equilibrium). The hold applies
regardless of throttle (brake wins at rest - matches brake-standing). Drive
and brake requests sum per wheel (net = drive - brake). The friction circle
caps delivered brake force inside tyre_solve; with front bias + load
transfer the rear wheels approach lock first under max brake - realistic
and stable (capped force, ~8.5 m/s^2 deceleration).
Rationale: "held / reversed via tyre" (task doc S2d): the force on the car
is still the tyre force Fx = C_x * s capped by the friction circle - the
brake never applies chassis-level force. A pure request model without the
hold cannot hold the car at rest: the C_x model has no static-friction band
(D-S2c-1's analysis), so brake torque at standstill would spin the wheels
backwards and push the car backwards - the hold is the minimal fix, the
same role the retired clamp played, now conditional on brake and at wheel
level. Limitation (documented): the hold absorbs small external forces at
rest (unlimited static friction); S2e grades/scenarios must revisit.

## D-S2d-6 - v>=0 clamp retired; reverse impossible by construction in S2d scenarios (2026-12-14)

Decision: retire the placeholder clamp in vrx_sim_step (and the stale
comment in vrx_phys_integrate_positions). Reverse cannot arise from the
drivetrain: no reverse gear (drive torque always >= 0 forward), brake hold
at rest, brake opposes vz (pushes forward if the car somehow moved
backwards), D-S2c-1 exact static equilibrium. The car can move backwards
only under an external test force (documented new behaviour - pinned by a
test). Drag sign handling under reverse is verified in the slice (drag must
oppose motion).
Rationale: the clamp was an S1c placeholder artefact (task doc: "retired in
S2d"); its original job (absorbing the ~53 N rearward residual) was already
done by D-S2c-1/D-S2c-6. Retiring it makes the step a pure function of
forces again and lets tests pin real reverse behaviour.

## D-S2d-7 - steering: rate-limited rack in S2d-2; column dynamics deferred (2026-12-14)

Decision: steering command = clamp(input->steering, +/-8192 tu) (+/-45 deg
front-wheel angle - generous; real max steer ~30-40 deg); vehicle.steering_angle
state moves toward the command at <= 512 tu/tick (~0.27 s from 0 to full
lock, ~169 deg/s front-wheel - a fast real input). On arrival state ==
command exactly. No column inertia / driver torque / aligning torque /
compliance (deferred - spec 8.4 "later" class; S2e candidate).
Rationale: resolves the ROADMAP S2d heading ("Drivetrain and steering")
vs the task doc's S2d list (drivetrain only) and D-S2c-2 ("Full rack /
column dynamics remain S2d") at minimal risk: steady-state behaviour is
unchanged (the skidpad linear region is untouched - the ramp only affects
the first ticks of step inputs; test-scale inputs <= 1024 tu arrive within
2 ticks), the rate limit is a real actuator constraint, ~15 lines + 1 test.
Full column dynamics are a feel refinement M2's exit does not need.

## D-S2d-8 - module boundary; constant retirement; drag stays (2026-12-14)

Decision: new engine/physics/vrx_drivetrain.[ch] with pure fx32 functions
(torque curve, kinematic rpm, gear selection, wheel-request assembly), no
I/O, no state (the harness owns state). vrx_sim.{c,h}: add the gear field;
retire VRX_SIM_MAX_THRUST / VRX_SIM_MAX_BRAKE; the harness stays thin
(calls the drivetrain, applies the hold between integration phases).
Quadratic drag (VRX_SIM_DRAG_C) stays chassis-level - the task doc's
"replace thrust/brake/drag" is read as thrust/brake (D-S2c-3 record: "the
quadratic drag stays chassis-level"; per-wheel/aero drag is the S2e pass).
Docs (docs/physics.md, docs/sim_harness.md) updated in-slice.

## D-S2d-9 - test ownership and slice plan (2026-12-14)

Re-pin in-slice (measure first, then pin, dated comments):
straight_line_invariants_unchanged (6 s speed/distance bands),
accel_monotonic_under_throttle (final band ~25-35 m/s),
sane_ranges_long_run (60 s speed ~37-39 m/s + distance ~1700-1900 m;
verify strict monotonicity at the force-equilibrium asymptote - net force
~29 N at 38 m/s = ~26 raw units/tick, positive but thin).
Expected green without changes (verify): offcentre_force_* (zero input),
near_range_limits, idle_state_unchanged, input_clamping (ramp absorbs the
1024 tu step), system_determinism_mixed_inputs (steering 32768 -> clamped
to 8192, memcmp still bit-identical), determinism_bit_identical (hold
makes v = 0 exactly), system_weight_transfer + system_ground_tracking
(direction-only / band checks; transfer magnitudes shift slightly with the
8750 N peak), all S1a/S1b/S2b unit tests, the tyre blend test.
New: drivetrain unit tests (curve endpoints/segments, rpm hand-calc, gear
selection + no-hunt, fx_req assembly hand-calc, brake sign/epsilon) and
system tests (gear progression, brake hold: v = 0 exactly + z constant,
launch from rest, reverse under external force, steering ramp + limit);
extend the reset test (gear == 1).
Slices: S2d-1 = drivetrain core (green), S2d-2 = steering rack (green).
The skidpad regression microtask stays deferred to S2e (not a blocker per
CURRENT_STATE; the drive change retunes skidpad numbers anyway).

## D-S2d-10 - S2d-lean re-scope: minimal path to S2e/S3; full D-S2d scope to backlog (2026-12-14 20:14)

Decision (owner instruction): S2d proceeds in a lean scope so the car can
be driven and iterated on PC sooner; the full D-S2d-9 scope is demoted to
a backlog to revisit, not discarded.

In focus now:
1. Finalize S2d-1 (WIP in the tree, wip-committed): re-pin the 5 stale
   checks with probe-measured values + dated comments (tests/test_vehicle.c:84,156,158;
   tests/test_physics.c:474,477 - exactly the D-S2d-9 re-pin list), add the
   3 minimal tests (brake hold vz == 0 exactly, launch from rest, gear
   progression), build + ctest green, delete the probe after use.
2. Defer S2d-2 rate-limited steering rack (D-S2d-7): instant steering from
   S2c is enough for PC iteration; the rack returns as a feel refinement.
3. Defer the rest of the D-S2d-9 battery (drivetrain unit tests,
   reverse-under-external-force, extended reset test); docs updates fold
   into S2e.
4. S2e lean, two bites: (a) keyboard-driven PC driver + extended telemetry
   line (gear, rpm, speed) - the PC iteration loop; (b) scenario tests
   (accelerate/brake/corner/slide) + handling balance.
5. S3: renderer first (window/track/car drawn from sim state), then
   camera/HUD/track generation.

Backlog (revisit after PC iteration starts): S2d-2 rack; full D-S2d-9 test
battery; docs updates if not folded into S2e.

Rationale: the D-S2d decisions were already deliberately minimal (instant
shifts, no converter/engine braking, open diff) - the design is done and
the drivetrain code (~150 lines pure fx32) exists in the tree. The tree is
red only on the 5 stale S1c-era bands D-S2d-9 predicted; re-pinning them
is mechanical, not design work. The owner's goal is to start PC testing/
iteration sooner; deferring polish keeps the green-tree precondition (the
re-pins) while cutting the surface that does not gate driving. Mandatory-
tier tests (determinism, saturation) are never deferred; the re-pinned
bands pin the driving feel during the deferral.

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

## D-S3-1 - S3 renderer backend: Proposal 1 CPU software renderer on small3dlib (owner-approved) (2026-12-16 00:17)

Decision (owner, session 10; gate lifted 2026-12-15, restated post-
compaction): S3 uses Proposal 1 - a super simple CPU software renderer
built on small3dlib (github.com/viteo/small3dlib). Grounding re-verified
2026-12-16 against the fetched README: CC0 1.0 public domain + patent/
trademark waiver; single header; pure C99; only 32-bit integer math
(S3L_Unit, S3L_FRACTIONS_PER_UNIT scale), no float by default; deps =
stdint only, no stdio, no heap; pixels via a user-supplied S3L_PIXEL_
FUNCTION callback; z-buffer or triangle-sort drawing modes; near-plane
clip strategies; perspective-correction modes; top-left rasterization
rule; Windows IS listed among tested platforms. Vendor the single header
under third_party/small3dlib/ (spec section 13 layout), pin the upstream
commit.
Rationale: the owner's goal is to find parallelism relevant to Saturn,
which has no dedicated GPU: the Saturn renderer's dominant cost is CPU-
side visibility/clipping/polygon prep with explicit ordering (spec 10/11),
so a CPU renderer on PC rehearses the same pipeline the SH-2 master/
slave port will need, and makes single-thread -> threaded rehearsal an
explicit exercise. Proposal 2 (Vulkan via sokol) was presented and
rejected: no VulkanSDK on this machine (only the runtime vulkan-1.dll),
sokol's Vulkan backend is experimental with X11-only window glue, raw
Vulkan is ~1-2k lines of plumbing, and a GPU would hide the CPU pipeline
Saturn needs. Known small3dlib risks recorded: integer-only camera can
look jerky (mitigation: S3L_USE_WIDER_TYPES, documented in README "Known
issues"); sort-mode triangle buffer capped by S3L_MAX_TRIANGLES_DRAWN;
no subpixel accuracy (PS1-style - acceptable for the flat-shaded target).

## D-S3-2 - Window/present layer: SDL2 via CMake FetchContent (2026-12-16 00:17)

Decision: the PC present layer is SDL2 - window creation, event/input
passthrough (the existing S2e-a keyboard driver in main.c stays), and a
scaled blit of the internal framebuffer. Fetched via CMake FetchContent
pinned to a release tag; the first configure needs network (documented
in the task doc). small3dlib itself stays dependency-free - no SDL
include inside the render path.
Rationale: small3dlib's own PC examples use SDL (programs/level.c);
spec section 19 lists SDL as a reference; SDL keeps the linux cross path
meaningful for vrx_core/vrx_tests even though the present glue is
_WIN32-guarded (D-S3-7). Raw Win32 rejected: no benefit (no GPU work to
do), more platform code to maintain. SDL3 not chosen: SDL2 is what the
small3dlib examples target and the conservative pick; revisit only if
SDL2 hits toolchain friction. Implementation risk: FetchContent + zig cc
on Windows - if SDL2's CMake misbehaves, fallback is a vendored prebuilt
or the raw Win32 present layer; settle at S3a implementation time.

## D-S3-3 - Renderer interface: engine/graphics/vrx_render.h, read-only sim coupling, portable headless render core (2026-12-16 00:17)

Decision: the engine-facing renderer interface lives in engine/graphics/
(vrx_render.h + vrx_render.c) per spec principle 2 (PC/Saturn/32X
backends implement the same interface). Minimal surface: init/resize/
frame/shutdown + a scene struct (car state, track mesh, camera). The
render path is a portable framebuffer routine (small3dlib, stdint-only,
no SDL) so it is headless-testable; the SDL2 present glue lives in
platforms/pc/pc_render.c (_WIN32-guarded). The renderer reads
vrx_sim_state each frame and NEVER writes it; vrx_sim_step stays a pure
function of (state, input); frozen S2c/S2d physics untouched.
Rationale: spec principle 1 keeps the core SDL-free (CMakeLists comment);
a portable render core + thin present glue makes the S4 Saturn backend a
re-plumbing of the same interface (VDP1 polygon push instead of an SDL
blit) and lets tests/test_render.c smoke-test rasterization on all
platforms (new suite 10).

## D-S3-4 - Internal resolution: fixed 640x480, scaled blit (2026-12-16 00:17)

Decision: S3a renders into a fixed 640x480 internal framebuffer; the PC
backend scales/blits to the window client size. The Saturn target
(320x224, spec section 10) is a backend concern, not an engine constant.
Rationale: a fixed internal resolution keeps small3dlib's integer grid
stable and makes per-stage timings comparable frame to frame; 4:3 retro
aspect matches the spec section 10 flat-shaded target; the scaling policy
can change in S3c+ without touching the interface.

## D-S3-5 - S3 slice plan: S3a renderer foundation / S3b track / S3c camera+HUD+lap timing / S3d debug view+model+scenery (2026-12-16 00:17)

Decision: S3 splits into four slices (docs/tasks/S3_pc_renderer.md), one
per session, renderer-first per D-S2d-10: S3a renderer foundation (window
+ small3dlib + interface + car/ground from sim state + minimal follow
camera + stage timing + headless smoke test); S3b track generation (write
docs/track_format.md, spline circuit, per-surface mu groundwork, boundary
collision, track tests); S3c camera + HUD + lap timing (full chase
camera, speed/RPM/gear/lap-time HUD, checkpoints); S3d spec-14 debug view
+ car model + scenery (D-S2e-4 lands here) + spec 16 timing/memory
accounting + Prototype 01 acceptance check. S3 exit: complete playable
lap on the test circuit (spec sections 14/15).
Backlog dispositions settled in this pass: spec-14 debug view/HUD ->
S3c/S3d (D-S2e-4); track format integration + per-surface mu -> S3b;
camera -> minimal follow in S3a, full chase in S3c; runtime setup params
-> post-S3 (unchanged); steering rack + D-S2d-9 battery -> backlog
(unchanged, D-S2d-10).
Rationale: mirrors the ROADMAP split candidates (renderer / track
generation / camera / HUD) with the debug view placed where D-S2e-4 said
it belongs (S3, alongside renderer/HUD); each slice is sized to finish
green in one context window (PROTOCOL v5).

## D-S3-6 - Pipeline stage separation + per-stage CPU timing from S3a; threading OUT of S3 scope (2026-12-16 00:17)

Decision: the S3a render path keeps explicit stages - scene collect ->
transform/cull -> rasterize -> present - each with per-stage CPU timing
output (spec section 16 requires per-frame CPU timing). No threading/
parallelism is implemented in S3.
Rationale: the owner's parallelism goal (Saturn SH-2 master/slave
rehearsal) needs a measured single-thread baseline first (spec principle
5: profile before optimising; spec section 11: begin with a single-CPU
implementation, then introduce explicit job/data ownership). Stage
separation + timing is the instrumentation that makes a later threading
experiment meaningful; small3dlib is single-threaded by design.

## D-S3-7 - Windows-first renderer guard (2026-12-16 00:17)

Decision: the SDL2 present layer compiles on _WIN32 only for now; the
Linux cross-build of the vrx exe keeps the existing S2e-a terminal
driver. vrx_core + vrx_tests remain fully cross-platform (the portable
render core + smoke test run everywhere).
Rationale: the dev machine is Windows and S3's exit is a playable lap on
PC; guarding the present layer avoids Linux SDL2 sysroot work S3 does not
need, while the headless smoke test keeps renderer coverage in ctest on
all platforms. Revisit if a Linux desktop target appears.



## D-S3-8 - small3dlib angle conventions verified empirically; render core sign-flips yaw (2026-12-17 01:28)

Decision: the S3a render core (engine/graphics/vrx_render.c) sign-flips
yaw when mapping engine state to small3dlib rotations. Verified facts
(throwaway sign probe, zig cc, 640x480, S3L_NEAR_CROSS_STRATEGY 2,
2026-12-16; findings also in CURRENT_STATE "Key facts learned"):
- +rotation.y turns the nose (+Z) toward -X = screen LEFT: OPPOSITE of
  the engine's +yaw = right. The core negates yaw to compensate.
- +rotation.x (nose up) and +rotation.z (right side down) MATCH the
  engine's +pitch / +roll. No flip needed.
- S3L_lookAt points the camera AT the target (small residual off-centre
  offset ~2% of screen width; fine for the S3a follow camera).
- Model-transform translation applies AFTER rotation: any offset that
  must rotate with the model (e.g. the car nose box) belongs in VERTEX
  space, not transform.translation. The S3a car mesh is therefore two
  static axis-aligned boxes authored in library units (body + raised
  forward nose), built once at init.
Suite 10 (tests/test_render.c: render_yaw_sign_right) pins the mapping
in ctest: +90 deg yaw must move the nose pixels to the screen RIGHT
half; the follow-camera smoke test additionally checks centroid
centring and the behind-camera cull stage.

## D-S3-9 - SDL2 FetchContent build: windres -> `zig rc` shim as CMAKE_RC_COMPILER (2026-12-17 01:28)

Decision: on this machine, SDL2 (FetchContent, release-2.32.10) is
configured with CMAKE_RC_COMPILER=C:/Users/admin/tools/vrx-toolchain/
windres.bat, a batch shim translating CMake's windres CLI (-O coff,
-DNAME[=VAL], -I<dir>, positional INPUT OUTPUT) to `zig rc` (Zig 0.17.1
ships a drop-in Win32 resource compiler).
Rationale: no mingw binutils (windres) installed; zig is the project's
sole toolchain (zig-cc.bat). The shim was hand-verified against SDL's
version.rc (produces a valid .obj) before wiring. Machine-level fact -
the shim lives outside the repo, next to zig-cc.bat; a fresh machine
needs the same shim or a real windres.

## D-S3-10 - S3a SEGFAULT root-caused: S3L_model3DInit counts are vertex/triangle counts, not component counts (2026-12-17 20:55)

Decision: vrx_render_init passes VERTEX and TRIANGLE counts to
S3L_model3DInit (car: 16/24, ground: 4/2), never component counts.
Root cause of the render_follow_camera_smoke SEGFAULT (exit 139, first
vrx_render_frame call): the inherited init passed component counts
(48/72 car, 12/6 ground). small3dlib multiplies internally -
_S3L_projectVertex reads model->triangles[triangleIndex*3 + corner] and
then model->vertices[vertexIndex*3 + axis] - so triangleCount=72 made
drawScene read index entries up to 215 from the 72-entry car table;
garbage uint16 indices (up to 65535) dereferenced ~786 KB past
g_car_verts -> SIGSEGV inside the first S3L_drawScene.
Related fixes in the same commit (dc03caa):
- Car mesh triangle table completed: the inherited initializer held only
  the 12 body-box triangles (36 entries); the declared [72] zero-filled
  12 degenerate triangles and left the nose box (verts 8-15)
  unreferenced, so render_yaw_sign_right (D-S3-8) could never pass.
  Added the 12 nose triangles mirroring the body winding (+8 offset).
- Defensive bounds guard in vrx_render_pixel: out-of-viewport pixels are
  ignored, never written (a bad coordinate must not corrupt the
  framebuffer).
Verified: build clean (-Wall -Wextra -Werror), vrx_tests exit 0, ctest
1/1; suite 10 = 6 tests / 19 checks, all green.
Debugging note (no debugger on this machine): the crash was localized
with setvbuf(stdout, NULL, _IONBF, 0) at main() start - the last [RUN]
line survives a SIGSEGV. Machine facts: LLVM lldb is broken here
(missing python311.dll; machine python = 3.14), no gdb, winpty unusable
in non-tty shells. If a live backtrace is ever needed: install MSYS2 +
mingw-w64 gdb, or Python 3.11 x64 to repair lldb.
