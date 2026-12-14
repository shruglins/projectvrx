# Checkpoint - 2026-12-14 21:58 - S2e-a - keyboard PC driver + telemetry

Status: S2e lean item (a) DONE and committed (d462914); tree GREEN; live
drive test passed; memory updated; next = S2e lean item (b).

## Done
- platforms/pc/main.c rewritten as the keyboard PC driver (D-S2e-1,
  commit d462914): W/Up throttle, S/Down brake, A/D or arrows steer
  (STEER_LOCK 2048 tu), R reset, Esc/Q quit (POSIX: Q only). Windows
  GetAsyncKeyState polling; POSIX termios raw + 700 ms hold timeout.
- Telemetry = engine formatter line + appended gear/rpm at 10 Hz; engine
  untouched (pure, no I/O). S1c scripted demo + S2a corner preview removed.
- Driver-side only: zero engine changes; S2c/S2d physics frozen-safe.
- Verified: strict build clean on both branches (-Wall -Wextra -Werror;
  win native + linux cross via zig cc); ctest 1/1 green (11 suites,
  155908 checks, 0 failures).
- Live drive test (SendInput key holds): idle gear=1 rpm=800; W 4 s ->
  20.7 m/s with 1->2 upshift at ~16.6 m/s (D-S2d-4 shift speeds); D 2 s ->
  right turn pos_x 0->19 m; Q clean exit "quit: 831 ticks".
- ROADMAP.md S2e marked [~] with item (a) done; DECISIONS.md D-S2e-1
  appended; CURRENT_STATE.md rewritten.

## In progress
- (nothing - clean handoff)

## Next action
S2e lean item (b): start the no-code decision pass for the scenario tests +
handling balance (docs/tasks/S2_vehicle_sim.md S2e DECIDE candidates:
scenario definitions, handling-balance targets, debug-view layout), record
in DECISIONS.md, then implement accelerate/brake/corner/slide scenario
tests - the Milestone 2 exit criterion.

## Open questions / blockers
- (none; the `vrx` exe CMake target lacks warning flags - cheap follow-up,
  recorded in CURRENT_STATE backlog)

## Verify
- "C:\Program Files\CMake\bin\cmake.exe" --build build  -> no work / clean
- "C:\Program Files\CMake\bin\ctest.exe" --test-dir build  -> 1/1 passed,
  0 failure(s)
- git log --oneline -3  -> d462914 on top (S2e-a), 724b850 (memory),
  876597c (S2d-1 final)
- git status --short  -> clean except ?? patch_context_tool.py