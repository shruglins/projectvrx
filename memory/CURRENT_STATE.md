# CURRENT_STATE - Project VRX

Last updated: 2026-12-20 14:31
Last session by: claude (S5-7, S5-8, LARGE-CONTEXT, cloud container)
Working tree: clean on s5-offroad-circuit (container clone). The owner's
checkout still has ?? patch_context_tool.py (carry-over 2).
Branch: s5-offroad-circuit, 3 commits on top of main cc3a0e4. Not merged,
not pushed (delivered to the owner's checkout as a local branch).
Active profile for next session: owner picks - see AGENTS.md.

## Where we are
S3 / M3 DONE and on main. S4-1..S4-8 on main; S4-9 (real consoles) is the
owner's. S5-1..S5-5 on main (D-S5-13..19).

## Active task: S5 racing features, S5-7 and S5-8 DONE, S5-6 not started
Owner directive 2026-12-20 (D-S5-20): "tackle S5 7-8" - off-road ground
physics and an off-road figure-8 circuit with a bridge over a tunnel,
small banked curves, small bumps only on the flat straight.
Done: S5-7 ground under each wheel (7ed9a7a), S5-8 figure 8 + circuit
selection (14bb6a8). Decisions D-S5-20..24 in memory/decisions/s5.md;
how it was checked in docs/tasks/S5_racing_features.md. Checkpoint:
memory/checkpoints/2026-12-20_1431_s5_7-8_code_complete.md.
New files: engine/world/track_offroad_8, vrx_circuits; tests/test_ground.c
(suite 19). PC: C = next circuit, argument "offroad" starts on it.

## Branches and worktrees
Leftover worktrees in .worktrees/ (ignored through .git/info/exclude):
s3b-collision, s3c-camera-hud, s3d-debug-scenery. All their commits are in
main; they can be removed.

## Open items (carry-overs)
1. SDL2d.dll is not copied next to vrx.exe by CMake; a clean build fails at
   launch until it is copied from build/_deps/sdl2-build/. Needs owner nod.
2. patch_context_tool.py (main checkout root, UNTRACKED): unrelated to VRX.
   Owner decision pending; do not commit or delete without an answer.
3. tools/check_context.py: llama-server down at last check. Claude: n/a.
4. Keyboard injection from agent sessions is blocked. The owner runs
   keyboard/drive checks - never retry injection.
5. Spec-9 track editor + binary export: post-S3 backlog (D-S3-12).
6. zig cc "AppDataDirUnavailable": set ZIG_GLOBAL_CACHE_DIR.
7. Ground-quad artifact (D-S3-30): hidden while scenery is on. Road
   triangles that would wrap are now dropped on circuits with relief only
   (D-S5-23); circuit v1 keeps the old path.
8. Spec 14 lists gamepad input; only the keyboard exists. Owner to decide.
9. No reverse gear (D-S2d-6); barrier drive-away assist instead (D-S3-35).
10. Fresh build dir from Git Bash: -DCMAKE_RANLIB:INTERNAL=: (D-S4).
11. OWNER, not blocking: one game with two modes, or two games (D-S5-12).
12. S5 not verified on Windows or the Saturn. Field pace is a first guess
   (D-S5-19, 22). Saturn HUD shows no race position; the disc does not
   check the race hash. Saturn stays on circuit v1 (D-S5-23).
13. Linux container gcc 13 needs -Wno-type-limits (tests/test_render.c:107)
   and -lm for vrx_tests; main.c's POSIX path needs _POSIX_C_SOURCE.
14. Figure 8 values to confirm by driving: bumps 3.5 cm, dirt grip 0.70,
   banking 6 deg, bridge ramps up to 15.7 % (D-S5-21/23).

## Verification commands (this machine, Windows)
- Build:  "C:/Program Files/CMake/bin/cmake.exe" --build build
- Tests:  "C:/Program Files/CMake/bin/ctest.exe" --test-dir build
- Saturn: docs/saturn_build.md (build in WSL, then tools\saturn_run.ps1).
- Run app: build/vrx.exe (needs SDL2d.dll beside it; Q closes);
  build/vrx.exe offroad starts on the figure 8, C switches circuit.
Last recorded green (2026-12-20 14:31, container, s5-offroad-circuit):
vrx_tests all suites PASS (gcc 13, also ASan/UBSan); circuit v1 race hash
af11e9c7; figure-8 race hash ab1c62d3 at tick 3921. Windows not run.

## Next action
1. Owner or local agent, on Windows: build + ctest on s5-offroad-circuit;
   expect 1/1 passed. A new CMake configure is needed (new source files).
2. Owner: drive build/vrx.exe offroad - the bumpy gravel straight, the
   tunnel, the bridge, the banked loops; say how bumps and grip feel.
3. Then merge to main if accepted.
Agents: S5-6 (tuning) waits for an owner directive.

## Handoff prompt
Read memory/PROTOCOL.md and follow it. memory/ is the authoritative record
of this project's progress, not this conversation. AGENTS.md says which
profile you are.
1. Read memory/CURRENT_STATE.md, the memory/DECISIONS.md index, then only
   memory/decisions/s5.md as the task needs.
2. Verify reality (git log, git status, build + ctest per this file) on
   branch s5-offroad-circuit.
3. S5-7 and S5-8 are committed on s5-offroad-circuit, not merged. Next is
   the Windows build + ctest and the owner's drive of the figure 8 (Next
   action). Do not start S5-6 without an owner directive.
