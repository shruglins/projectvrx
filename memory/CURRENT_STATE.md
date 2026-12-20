# CURRENT_STATE - Project VRX

Last updated: 2026-12-20 23:29
Last session by: claude (road marks on the test circuit, branch asphalt-road-markings)
Working tree: clean except ?? patch_context_tool.py (main checkout, carry-over 2).
Branch: main. saturn-physics-second-cpu (D-S5-33) and
saturn-circuit-button-fix (D-S5-32) merged 2026-12-20 22:38 (owner: "merge
both branches now to main"). main pushed to origin 2026-12-20 22:42
(owner's word). main is not checked out in any folder.
Active profile for next session: owner picks - see AGENTS.md.

## Road marks (D-MARK-1..3): branch asphalt-road-markings, NOT merged
Owner asked 2026-12-20 22:00 (Virtua Racing style lines, skid marks,
patches; test circuit only, figure-8 ideas as a proposal). Code a5f2bbb in
.worktrees/asphalt-road-markings. PC build + ctest green; Saturn disc
built, commands 2 and 3 same as the PC, six-car start 18.9 -> 22.4 ms avg.
Figure-8 proposal: Claude Doc (link in decisions/marks.md). Waits for the
owner: look, then merge or not. Not pushed.

## Physics on the second CPU (D-S5-33), merged to main
Owner asked 2026-12-20 ("move all the physics to the second CPU").
New platforms/saturn/sat_slave.c/.h; sat_game.c runs the ticks there, one
picture ahead of the drawing. Figure-8 six-car start: 41.5 -> 27.9 ms avg,
57.5 -> 34.8 worst, late 174 -> 1. All runner commands same as the PC.
Owner drove it: "works great". Not on a real Saturn. PC not rebuilt: no PC
file changed.

## Close chase camera: on main and pushed (D-CAM-4)

## Where we are
S3 / M3 DONE and on main. S4-1..S4-8 on main; S4-9 (real consoles) is the
owner's. S5-1..S5-5, S5-7, S5-8 on main
(D-S5-13..25).

## Car models + flat shading: accepted by the owner, merged to main
Owner 2026-12-20 ("flat shaded looks good, please merge it to main").
main fast-forwarded fa1b8b7 -> eb1dda2 (cars-1..3, D-CAR-1..6 in
memory/decisions/cars.md). Select: Saturn pad Y, PC key M or "bmw" /
"focus" / "mx5". Saturn worst picture 22.4 ms, 244 quads (one car).
The Saturn build fault of S5-8 is fixed on main. NO ACTIVE TASK.
Pushed to origin/main 2026-12-20 (owner asked).

## S5 (S5-7 and S5-8 accepted and merged; S5-6 not started)
Owner directive 2026-12-20 (D-S5-20): "tackle S5 7-8" - off-road ground
physics and an off-road figure-8 circuit with a bridge over a tunnel,
small banked curves, small bumps only on the flat straight.
Done: S5-7 ground under each wheel (7ed9a7a), S5-8 figure 8 + circuit
selection (14bb6a8). Decisions D-S5-20..25 in memory/decisions/s5.md;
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
12. S5 builds and passes on Windows; not verified on the Saturn. Field pace is a first guess
   (D-S5-19, 22). Saturn HUD shows no race position. Saturn boots on
   circuit v1; R or Z switches to the figure 8 (D-S5-28, 32). Physics on
   the second CPU (D-S5-33) adds one picture of input delay.
13. Linux container gcc 13 needs -Wno-type-limits (tests/test_render.c:107)
   and -lm for vrx_tests; main.c's POSIX path needs _POSIX_C_SOURCE.
14. BACKLOG: revisit the bump system. The owner drove the figure 8 and is
   not convinced by the bumpy straight (D-S5-25). Ask what feels wrong
   before changing anything. Other figure-8 values: no objection.

## Verification commands (this machine, Windows)
- Build:  "C:/Program Files/CMake/bin/cmake.exe" --build build
- Tests:  "C:/Program Files/CMake/bin/ctest.exe" --test-dir build
- Saturn: docs/saturn_build.md (build in WSL, then tools\saturn_run.ps1).
- Run app: build/vrx.exe (needs SDL2d.dll beside it; Q closes);
  build/vrx.exe offroad starts on the figure 8, C switches circuit.
Last recorded green (2026-12-20 20:07, main 0843508): PC build +
ctest 1/1, Saturn build (normal disc), runner commands 3 and 4 same as the
PC. Before, on the branch: PC build +
ctest 1/1, Saturn build, runner commands 2, 3, 4, 5 and 5,6 same as the PC.
Before (2026-12-20 17:20, main eb1dda2, Windows + Saturn): build
OK, ctest 1/1 passed; circuit v1 race hash af11e9c7; figure-8 race hash
ab1c62d3 at tick 3921. Same hashes as the Linux container.

## Next action
asphalt-road-markings (D-MARK-1..3) waits for the owner's look and word on
merging; figure-8 marks wait for the owner's pick from the proposal.
NO ACTIVE TASK on main. Both Saturn branches are merged to local main (D-S5-32,
33) and pushed to origin. Start nothing without a
directive (D-S5-31 still holds for physics speed work; four cars stays a
fallback only). Main checkout is still on saturn-circuit-button-fix.
saturn-resolution-352 (by: claude, D-S5-34) is merged to main and pushed
(owner 2026-12-20 22:53): the disc at 352x240, CPUs at 28.64 MHz. Figure-8
start 27.9 -> 27.2 ms avg, test circuit 19.4 -> 18.9; races same as the PC.

## Handoff prompt
Read memory/PROTOCOL.md and follow it. memory/ is the authoritative record
of this project's progress, not this conversation. AGENTS.md says which
profile you are.
1. Read memory/CURRENT_STATE.md, the memory/DECISIONS.md index, then only
   memory/decisions/s5.md as the task needs (D-S5-31..33 for the Saturn).
2. Verify reality (git log, git status; Saturn build + runner command 4
   per docs/saturn_build.md) on main.
3. asphalt-road-markings is not merged (D-MARK-1..3). NO ACTIVE TASK on
   main. No new speed work without a
   directive.
