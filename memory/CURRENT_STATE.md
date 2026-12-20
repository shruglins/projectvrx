# CURRENT_STATE - Project VRX

Last updated: 2026-12-20 14:13
Last session by: claude (S5-1..S5-5, LARGE-CONTEXT, cloud container)
Working tree: clean on s5-race-field (container clone). The owner's
checkout still has ?? patch_context_tool.py (carry-over 2).
Branch: s5-race-field, 7 commits on top of main e5f17f9. Not merged.
Active profile for next session: owner picks - see AGENTS.md.

## Where we are
S3 / M3 is DONE: the owner drove the combined build and accepted it
(2026-12-20), and it is merged to main. S3b-5/6 D-S3-34..36, S3c D-S3-37..42,
S3d D-S3-43..48, shared text overlay D-S3-33. Per-criterion evidence is in
docs/tasks/S3_pc_renderer.md, S3d "acceptance check".
Checkpoint: memory/checkpoints/2026-12-19_2355_s3bcd_code_complete.md.

## Active task: S5 racing features, items S5-1..S5-5 DONE, stop before S5-6
Owner directive 2026-12-20 12:47 (D-S5-13): start S5 tasks 1-5, stop
before 6. Decisions D-S5-13..19 in memory/decisions/s5.md; task list and
how it was checked in docs/tasks/S5_racing_features.md.
Done: S5-1 several cars (172c12c), S5-2 lines (07c7cc6), S5-3 opponent
control (bdd5145), S5-4 contact (40708a2), S5-5 grid, positions, HUD, PC
and Saturn wiring (ffa6788). Checkpoint:
memory/checkpoints/2026-12-20_1413_s5_1-5_code_complete.md.
New files: engine/ai/vrx_line, vrx_opponent, vrx_race; engine/physics/
vrx_contact; tests/test_race.c (suite 18).
S4: S4-1..S4-8 done and on main; S4-9 (real consoles) is the owner's.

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
12. S5 not verified on Windows or the Saturn (see Next action). Field
   pace and overtaking are first guesses (D-S5-19). Saturn HUD shows no
   race position; the disc does not check the race hash (af11e9c7).
13. Linux container gcc 13 needs -Wno-type-limits (tests/test_render.c:107)
   and -lm for vrx_tests; platforms/pc/main.c's POSIX path needs
   _POSIX_C_SOURCE under -std=c99. Older than S5; not fixed.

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
1. Owner or local agent, on Windows: build + ctest (commands above) on
   s5-race-field; expect 1/1 passed (suite 18 race included).
2. Owner: drive build/vrx.exe - a 3-lap race from the back of the grid;
   R restarts. Say how the opponents' pace and overtaking feel.
3. Saturn: build in WSL (docs/saturn_build.md), Z check (must still say
   SAME AS THE PC: the driven-laps check runs a one-car race), then drive
   with X on and note the physics stage with five opponents.
Agents: S5-6 (tuning) waits for an owner directive.

## Handoff prompt
Read memory/PROTOCOL.md and follow it. memory/ is the authoritative record
of this project's progress, not this conversation. AGENTS.md says which
profile you are.
1. Read memory/CURRENT_STATE.md, the memory/DECISIONS.md index, then only
   memory/decisions/s5.md (S5) or s4.md (S4) as the task needs.
2. Verify reality (git log, git status, build + ctest per this file) on
   branch s5-race-field.
3. S5-1..S5-5 are committed on s5-race-field, not merged. Next is the
   Windows build + ctest and the owner's drive (Next action). Do not start
   S5-6 without an owner directive.
