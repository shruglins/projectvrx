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
