# CURRENT_STATE - Project VRX

Last updated: 2026-12-20 01:01
Last session by: claude (S4 Saturn plan, docs only)
Working tree: clean except ?? patch_context_tool.py.
Branch: s4-saturn-plan (local, not pushed, not merged; from main b1be12a).
Active profile for next session: owner picks - see AGENTS.md.

## Where we are
S3 / M3 is DONE: the owner drove the combined build and accepted it
(2026-12-20), and it is merged to main. S3b-5/6 D-S3-34..36, S3c D-S3-37..42,
S3d D-S3-43..48, shared text overlay D-S3-33. Per-criterion evidence is in
docs/tasks/S3_pc_renderer.md, S3d "acceptance check".
Checkpoint: memory/checkpoints/2026-12-19_2355_s3bcd_code_complete.md.

## Active task: NO ACTIVE TASK
Camera smoothing (D-S3-49/50) is done: the owner drove it and accepted it
(2026-12-20); merged to main. S5 scope is recorded (D-S5-1..12,
docs/tasks/S5_racing_features.md) but S5 is not started. Wait for an owner
directive.
S4 plan is written on branch s4-saturn-plan (D-S4-1..9,
docs/tasks/S4_saturn_port.md), not started. Three owner questions are open
there: loading discs on a real Saturn, NTSC first (D-S4-3), controllers
(D-S4-7). None blocks S4-1.

## Branches and worktrees
Leftover worktrees in .worktrees/ (ignored through .git/info/exclude):
s3b-collision, s3c-camera-hud, s3d-debug-scenery. All their commits are in
main; they can be removed.

## Open items (carry-overs)
1. SDL2d.dll is not copied next to vrx.exe by CMake; a clean build fails at
   launch until it is copied from build/_deps/sdl2-build/. Needs owner nod.
2. patch_context_tool.py (main checkout root, UNTRACKED): unrelated to VRX.
   Owner decision pending; do not commit or delete without an answer.
3. tools/check_context.py: llama-server (port 8888) down at last check.
   Claude: not applicable.
4. Keyboard injection from agent sessions is blocked. The owner runs
   keyboard/drive checks - never retry injection.
5. Spec-9 track editor + binary export: post-S3 backlog (D-S3-12).
6. zig cc "AppDataDirUnavailable": set ZIG_GLOBAL_CACHE_DIR (the toolchain
   uses C:\Users\admin\tools\zig-cache).
7. Ground-quad artifact (D-S3-30): not fixed, but hidden while scenery is
   on (ground-coloured backdrop). Likely cause: int16 screen-coordinate
   wrap in small3dlib (D-S3-48, inferred, not tested). The road mesh could
   wrap the same way; not seen.
8. Spec 14 scope lists controller (gamepad) input; only the keyboard exists.
   No S3 item covers it. Owner to decide.
9. No reverse gear (D-S2d-6); the barrier has a drive-away assist instead
   (D-S3-35).
10. Fresh build dir from Git Bash: pass the ranlib placeholder as
   -DCMAKE_RANLIB:INTERNAL=: (untyped, it becomes a path and archiving
   fails).

11. OWNER, not blocking: one game with circuit and off-road modes, or two
   games (D-S5-12).

## Verification commands (this machine, Windows)
- Build:  "C:/Program Files/CMake/bin/cmake.exe" --build build
- Tests:  "C:/Program Files/CMake/bin/ctest.exe" --test-dir build
- Linux cross-build (from repo root; list the .c files explicitly; engine/*/*.c and
  tests/*.c as of 2026-12-19, plus -lm; prefix the zig cache env var
  if needed): C:/Users/admin/tools/zig-x86_64-windows-0.17.1/zig.exe cc
  -target x86_64-linux-gnu -std=c99 -Wall -Wextra -Werror -Iengine
  -Ithird_party/small3dlib <engine/core,math,physics,graphics,world .c +
  tests/*.c> -o build/vrx_tests_linux
- Run app: build/vrx.exe (needs SDL2d.dll beside it; Q closes).
Re-checked 2026-12-20 01:01 on s4-saturn-plan: build and ctest 1/1.
Last recorded green (2026-12-20 00:06, branch camera-smoothing): build clean, ctest 1/1
(15 suites, 131 tests), Linux cross-build of tests and app compiled, not run;
vrx.exe started and rendered for 6 s (~12 ms per frame, debug build).

## Next action
Ask the owner for the three S4 answers and whether to start S4-1 (ROADMAP.md
lists the milestones).

## Handoff prompt
Read memory/PROTOCOL.md and follow it. memory/ is the authoritative record
of this project's progress, not this conversation. AGENTS.md says which
profile you are.
1. Read memory/CURRENT_STATE.md, the memory/DECISIONS.md index, then only
   the entries the task cites (S4: memory/decisions/s4.md; S5: s5.md).
2. Verify reality (git log, git status, build + ctest per this file).
3. Scope: no active task; wait for an owner directive.
