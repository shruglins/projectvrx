# CURRENT_STATE - Project VRX

Last updated: 2026-12-10 22:36 (shell clock)

## Where we are
S2b is COMPLETE, including the sim-level wiring follow-up:
- Wiring (525084c): reset places the car at the static lever-rule
  equilibrium (D-S2b-6); step applies gravity + suspension forces along
  the body up-axis + ground-level thrust/brake with CG_HEIGHT lever arm +
  no-reverse clamp (D-S2b-7).
- Engine fix (D-S2b-8, uncommitted at checkpoint time - now committed):
  damper comp_rate was v_mount . down_axis (added v_z*sin(pitch): contact
  sliding is not compression; ~745 N/wheel at 63 m/s + 0.25 deg). Now
  v_mount.y / down_axis.y in engine AND tests/fp_ref.c.
- Three new system tests (test_suspension.c): system_ground_tracking,
  system_weight_transfer, system_determinism_mixed_inputs. Suite: 11
  tests / 155124 checks / 0 failures. ctest 1/1.
- Docs updated: physics.md (Suspension S2b section), ROADMAP S2b note,
  task doc (sub-items 1-2 [x]).

## Tooling (meta, updated 2026-12-10)
- Context-usage detection: run `python tools/check_context.py` (llama-server
  /slots; Bearer key from gitignored .api_key). Prints ContextLimit /
  TokensUsed / TokensRemaining / UsagePercent + threshold hints.
  get_context_status tool is BROKEN (chat-template render error) - do not
  call it. PROTOCOL v4 / D-MEM-4. ContextLimit to reuse: 115456 (65% ~
  75.0k, 80% ~ 92.4k) - limit rotated again 2026-12-10 22:36 (was 120576;
  n_ctx changes). Latest reading: 23866 / 20.67%.
  Session-start verification 2026-12-10 22:36: build up-to-date (ninja no
  work to do), ctest 1/1, tree clean except documented-untracked
  patch_context_tool.py; S2b commits 525084c/e84c53d/ae14634 in history.

## Verification commands (from repo root)
- "C:\Program Files\CMake\bin\cmake.exe" --build build
- "C:\Program Files\CMake\bin\ctest.exe" --test-dir build
  (expected: 1/1 passed)
- git log --oneline -3 / git status --short (expect clean tree after the
  two commits below)

## Key facts learned this session (don't re-derive)
- fx_turn is uint16_t; compare angles with a signed helper (turn_signed),
  not raw <= bounds.
- Ride height after the D-S2b-8 fix: |dy| < 3 mm through accel; 60 s
  full throttle returns to exact static equilibrium (dy = 0.05 mm).
- Idle creep is REAL and documented: ~0.044 m/s^2 forward, drag-capped
  ~5 m/s (nose-heavy equilibrium pitch -47 turn units + up-axis forces +
  no tyre shear). Tests allow it (< 0.01 m/s at standstill, bounded).
- Brake test: after stopping, creep restarts the car between brake ticks
  (brake only acts while v > 0) - v jitters 0 <-> ~200 turn units.
- mg = 11772 N; static split front 6232 N / rear 5540 N; accel 120 t:
  4878/6896; brake: ~8400/~3400 N.
- probe_wire.c (tools/) has 9 debug sections incl. SL/LONG60/IDLE-detail;
  rebuild command in git history (zig-cc -Iengine ...).

## Remaining work
- S2c (tyres) STARTED 2026-12-10 22:40, owner-approved scope:
  (1) task-doc scope as written; (2) minimal steer-angle input lands in S2c
  (slip angle needs it; full steering/rack stays S2d); (3) S2b leftovers ride
  along: spec 8.1 suspension-length wheel state field (S2b item 4) AND the
  idle-creep fix via tyre shear. Open question to settle during design: keep
  up-axis suspension force direction or switch to world-vertical when the
  tyre model lands.

## Handoff prompt (paste this to resume)
Read memory/PROTOCOL.md and follow it. memory/ is the authoritative record
of this project's progress, not this conversation.
1. Read memory/CURRENT_STATE.md, then memory/DECISIONS.md.
2. Verify the recorded state against reality (git status + the verification
   commands in CURRENT_STATE.md). Reconcile memory first if it differs.
3. S2b is fully complete (wiring + D-S2b-8 damper fix + 3 system tests,
   ctest 1/1). The next roadmap task is S2c (tyres) - confirm scope with
   the owner before starting; do not restart S2b work.
