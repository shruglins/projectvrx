# CURRENT_STATE - Project VRX

Last updated: 2026-12-20 13:18
Last session by: claude (S4 Saturn port, steps 1-8)
Working tree: clean except ?? patch_context_tool.py.
Branch: s4-saturn-port (from main 909cb37). Not pushed, not merged: ask the
owner first.
Active profile for next session: owner picks - see AGENTS.md.

## Where we are
S3 / M3 is DONE: the owner drove the combined build and accepted it
(2026-12-20), and it is merged to main. S3b-5/6 D-S3-34..36, S3c D-S3-37..42,
S3d D-S3-43..48, shared text overlay D-S3-33. Per-criterion evidence is in
docs/tasks/S3_pc_renderer.md, S3d "acceptance check".
Checkpoint: memory/checkpoints/2026-12-19_2355_s3bcd_code_complete.md.

## NO ACTIVE TASK. Last: S4 Saturn port, S4-1 to S4-8, done
Owner directive 2026-12-20: do the first 8 steps of
docs/tasks/S4_saturn_port.md in order, one commit per step. S4-9 (real
consoles) is out of scope.
Done: S4-1 (build, determinism check, runner; D-S4-11/12).
S4-2 (faster engine, 10.5 -> 2.7 ms per step in Ymir; D-S4-13).
S4-3 (game loop, pad, driven laps equal on PC and disc; D-S4-14).
S4-4 (shared scene and palette, fixed-point camera and quad list; D-S4-15).
S4-5 (road on VDP1, 30 FPS in Ymir; D-S4-16).
S4-6 (car, barriers, trees and gantry as depth-sorted quads, 30 FPS in Ymir; D-S4-17).
S4-7 (sky, ground and HUD on VDP2, same values as the PC; D-S4-18).
S4-8 (stage times, tables filled, no picture over 33.3 ms in three laps; D-S4-19).

Background: S5 scope is recorded (D-S5-1..12, docs/tasks/S5_racing_features.md),
not started.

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
- Saturn: docs/saturn_build.md (build in WSL, then tools\saturn_run.ps1).
- Run app: build/vrx.exe (needs SDL2d.dll beside it; Q closes).
Re-checked 2026-12-20 01:01 on s4-saturn-plan: build and ctest 1/1.
Last recorded green (2026-12-20, s4-saturn-port, after S4-8): build clean, ctest 1/1,
Linux cross-build of the tests compiled and passed in WSL, PC pictures same hash
as before S4, vrx.exe started for 6 s; Saturn disc: determinism check and three
driven laps (one since D-MEM-9) equal to the PC in Ymir. Pad presses on the disc: not checked, owner.

## Next action
S4-9, real hardware, is the owner's: load build-saturn/vrx.cue through the SAROO, press Z (hashes must say SAME AS THE PC), drive with X on (stage times), compare with the Ymir table in docs/tasks/S4_saturn_port.md. Agents: wait for the owner's directive; pushing or merging s4-saturn-port needs the owner's yes.

## Handoff prompt
Read memory/PROTOCOL.md and follow it. memory/ is the authoritative record
of this project's progress, not this conversation. AGENTS.md says which
profile you are.
1. Read memory/CURRENT_STATE.md, the memory/DECISIONS.md index, then only
   the entries the task cites (S4: memory/decisions/s4.md; S5: s5.md).
2. Verify reality (git log, git status, build + ctest per this file).
3. S4-1..S4-8 are done on s4-saturn-port. Next is S4-9 on the owner's
   consoles; start nothing without an owner directive.
