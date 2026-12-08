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

## S2b (provisional - confirm values when the tests go green)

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
