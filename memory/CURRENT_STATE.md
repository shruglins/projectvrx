# CURRENT_STATE - Project VRX

Last updated: 2026-12-20 00:01
Last session by: claude (S3 merged to main; camera smoothing in progress)
Working tree: clean except ?? patch_context_tool.py.
Active profile for next session: owner picks - see AGENTS.md.

## Where we are
S3 / M3 is DONE: the owner drove the combined build and accepted it
(2026-12-20), and it is merged to main. S3b-5/6 D-S3-34..36, S3c D-S3-37..42,
S3d D-S3-43..48, shared text overlay D-S3-33. Per-criterion evidence is in
docs/tasks/S3_pc_renderer.md, S3d "acceptance check".
Checkpoint: memory/checkpoints/2026-12-19_2355_s3bcd_code_complete.md.

## Active task: chase camera jerks when a turn starts
Owner report after the drive check (2026-12-20): the camera is jerky when you
start turning. Everything else was fine.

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
Last recorded green (2026-12-19 23:55, combined branch): build clean, ctest 1/1
(15 suites, 129 tests), Linux cross-build of tests and app compiled, not
run; vrx.exe started and rendered for 5 s (~12 ms per frame, debug build).

## Next action
Find the cause of the camera jerk (candidates: small3dlib's 512 angle steps
per turn, D-S3-37 known limit; the look-ahead following raw yaw; instant
keyboard steering), fix it, add a test, then ask the owner to drive again.

## Handoff prompt
Read memory/PROTOCOL.md and follow it. memory/ is the authoritative record
of this project's progress, not this conversation. AGENTS.md says which
profile you are.
1. Read memory/CURRENT_STATE.md, the memory/DECISIONS.md index, then only
   the D-S3-33..48 entries of memory/decisions/s3.md that the task cites.
2. Verify reality (git log, git status, build + ctest per this file).
3. Scope: the active task above. After it, wait for an owner directive.
