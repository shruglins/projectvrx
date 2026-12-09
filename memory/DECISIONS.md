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
