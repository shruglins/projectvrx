# Checkpoint - 2026-12-13 21:27 - S2c baseline - session A green tree

Status: baseline complete - tree green, S2c WIP landed, memory updated.

## Done
- Triaged all 5 failing tests (80 failed checks): invalidated expectations
  from S2c tyres, no engine bug. Updated with measured values (D-BASE-1).
- Keep decision: engine WIP fixes (sign fix, blend, include) + test
  call sites committed slice-named on top of d9cbea3 (93e8520); test
  expectation updates in 664c574.
- Scratch probes deleted (probe_s2c, probe_lowspeed, probe_straight_vx,
  probe_baseline_values, fx32_spy); patch_context_tool.py stays
  untracked (intentional).
- DECISIONS.md: D-S2c-4, D-S2c-5 reconstructed from code citations;
  D-BASE-1 added.
- PROTOCOL.md v5: session partitioning + test ownership rules.
- Suite: 11 tests, ctest 1/1, 0 failures.

## In progress
- (nothing - session ended clean)

## Next action
Session B: S2c validation pass - write the steady-state cornering
(skidpad) test and measure cornering plausibility at C_alpha = 40 kN/rad.

## Open questions / blockers
- Is C_alpha = 40 kN/rad simcade-plausible? (skidpad test decides; re-pin
  the 5 marked bands after any retune)
- Tyre-force direction: ground-plane-constrain or keep the pitch-coupled
  leak (|vy| peak 0.0134 m/s)?
- Idle creep: resolved by tyre shear or still present?
- Low-speed blend has no dedicated reproducing test.

## Verify
- "C:\Program Files\CMake\bin\ctest.exe" --test-dir build -> 1/1 passed
- git log --oneline -5: memory commit, 664c574 (tests), 93e8520 (wip
  build fixes), d9cbea3 (S2c WIP), f41fb99
- git status --short: only ?? patch_context_tool.py
