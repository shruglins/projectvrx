# CURRENT_STATE - Project VRX

Last updated: 2026-12-19 23:55
Last session by: claude (S3b-5, S3b-6, S3c, S3d; owner directive 2026-12-19)
Working tree: clean on branch claude/project-thread-5e8zig. NOT merged to
main and not pushed; merging is the owner's call.
Active profile for next session: owner picks - see AGENTS.md.

## Where we are
All S3 code items are done: S3b-5/6 (barrier + collision suite, D-S3-34..36),
S3c (chase camera, HUD, lap timing, D-S3-37..42), S3d (debug view, scenery,
timing, memory, D-S3-43..48); shared text overlay D-S3-33. S3 / M3 is NOT
closed: it needs the owner drive check below. Per-criterion evidence is in
docs/tasks/S3_pc_renderer.md, S3d "acceptance check".
Checkpoint: memory/checkpoints/2026-12-19_2355_s3bcd_code_complete.md.

## Active task: NONE
Waiting for the owner drive check and merge decision. Do NOT start anything
else without an owner directive.

## Branches and worktrees
Work was done in .worktrees/ (ignored through .git/info/exclude):
s3b-collision, s3c-camera-hud, s3d-debug-scenery hold the separate slices.
claude/project-thread-5e8zig combines them plus integration fixes and is
the one to merge; it is checked out in .worktrees/s3b-collision. Remove the
worktrees (git worktree remove) after the merge.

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
Owner drive check of .worktrees/s3b-collision/build/vrx.exe:
1. Drive a full lap; the HUD lap panel shows last and best.
2. Run onto the grass, scrape the barrier, hit it nose-first, then hold W
   and steer: the car must turn off the wall.
3. F1 toggles the debug view. R restarts at once, without a fast-forward.
4. Judge the chase camera feel.
If accepted: merge to main, tick the S3d acceptance box and S3 in ROADMAP.

## Handoff prompt
Read memory/PROTOCOL.md and follow it. memory/ is the authoritative record
of this project's progress, not this conversation. AGENTS.md says which
profile you are.
1. Read memory/CURRENT_STATE.md, the memory/DECISIONS.md index, then only
   the D-S3-33..48 entries of memory/decisions/s3.md that the task cites.
2. Verify reality (git log, git status, build + ctest per this file).
3. Scope - WAIT FOR AN OWNER DIRECTIVE: the S3 drive check result and the
   merge decision come first.
