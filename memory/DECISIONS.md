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

