# CURRENT_STATE - Project VRX

Last updated: 2026-12-21 20:41
Last session by: claude (buggy + off-road handling, D-BUG-1..8, 20..21)
BUGGY (owner task 2026-12-21 16:03, decisions/buggy.md): branch
buggy-offroad (.worktrees/buggy-offroad), on top of offroad-road-marks;
NOT merged, NOT pushed. Commits buggy-0..7 (task 8 not done, owner: "don't
do 8 for now"); side branches buggy-sidewinder-baseline, buggy-car-params,
buggy-model are merged into it. Per-car parameter table (saloons bit for
bit as before), buggy physics + landing assist, buggy model (soft top),
fourth car in the menus with circuits greyed per car (Sidewinder = buggy
only), six buggies on the Sidewinder with their own opponent pace
(Sidewinder pins re-pinned: 883f424a, lap 4388 ef5f899f), chase cameras
ease their height on jumps; opponent buggies jump (buggy-9, D-BUG-8,
owner 19:17; Sidewinder re-pinned 5d9597c8, lap 4981 e4a30711, Saturn same
as the PC, 0 late). Each task: PC build, ctest green, PC launch,
Saturn disc built; one PC-vs-Saturn check after task 1 (same, 873d4c00).
Full checklist only when the owner asks. Working tree clean on
buggy-offroad (main checkout still has ?? patch_context_tool.py).
OFF-ROAD MARKS (owner task 2026-12-21 14:04, D-OFFM-1..3 in
decisions/offroad_marks.md): branch offroad-road-marks, on top of
sidewinder-offroad-circuit; NOT merged, NOT pushed. Ruts, slide marks,
kerbs, bump tops, jump lips and landings, gravel stones, bridge deck.
PC ctest green; Saturn same races as the PC; Sidewinder 0 late, figure 8
start 5 late (was at the limit already): owner's call.
SIDEWINDER (owner task 2026-12-21, D-SW-1..8 in decisions/sidewinder.md):
branch sidewinder-offroad-circuit (from main c42a8bb, main checkout), NOT
merged, NOT pushed; waits for the owner's drive and word. Circuit id 2 on
PC and Saturn (menu square 3; PC argument "sidewinder"). Terrain features
(vrx_track_feature), mud surface, bump stop on relief circuits. PC build +
ctest green; Saturn 7,2,0 same as the PC, 0 late (24.4 ms avg), 4 unchanged.
Cars beyond a hill crest are hidden on the Saturn (D-SW-8).
Race HUD on the Saturn (D-HUD-1): merged to main (fast-forward 3e0ea18 ->
ac88691) and pushed to origin 2026-12-21 11:42 (owner: "merge to main and
push to github"); the push also carried the camera switch. Owner rule
(D-HUD-2): no extra tests when merging to main unless the owner asks.
Camera switch (D-CAMSW-1..4) on branch camera-switch (.worktrees/camera-switch),
merged to local main by fast-forward (owner asked for the merge); main NOT
pushed (owner has not said so). PC key V, Saturn pad L (on release) cycle
chase / top / top-rotate / circuit / map. Branches topdown-follow-camera and
topdown-circuit-camera are in it.
The owner's car shapes (D-CAR-8) merged to local main (fast-forward
cb11575 -> a5b8e19); main NOT pushed since (owner asked for the merge only).
Working tree: clean on prerace-menus (.worktrees/prerace-menus); main checkout
still has ?? patch_context_tool.py (carry-over 2).
Branch: main = prerace-menus (fast-forward fc96df2 -> 28c1f52, owner 2026-12-20
"looks good, merge to main"), main pushed to origin 2026-12-21 (owner said merge
only). main is checked out in .worktrees/_menu_base.
asphalt-road-markings (D-MARK-1..4) merged to local main 2026-12-21 00:17
(owner: "remove one third of the skidmarks and we're good to go"). main
pushed to origin 2026-12-21 00:19 (owner: "push to main"), with the menus.
Active profile for next session: owner picks - see AGENTS.md.

## Road marks (D-MARK-1..4), merged to local main
Owner asked 2026-12-20: Virtua Racing style edge lines, dashed centre
line, skid marks around curves, patched asphalt; test circuit only.
engine/graphics/vrx_road_marks.c/.h, circuit flag road_marks. Saturn
six-car start 18.9 -> 22.0 ms avg; races same as the PC. Figure-8 ideas
in a Claude Doc (link in decisions/marks.md), waiting for the owner's pick.

## Pre-race menus (D-MENU-1..5), merged to local main
Owner asked 2026-12-20: main screen (PROJECT VRX; ARCADE, CAREER, OPTIONS,
the last two not selectable), car selection (three cars in squares, black /
yellow when selected), circuit selection (track lines, third square empty),
then the race. Cars renamed Autobahn 3 / Henry F / Bird Roadster.
Files: engine/graphics/vrx_menu.c/.h (logic + layout, both platforms),
vrx_menu_render.c/.h (PC), platforms/saturn/sat_menu.c/.h, tests/test_menu.c
(suite 20), tools/menu_preview.c. PC "--no-menu" skips it; Saturn runner
command 6 scripts it. Saturn race times unchanged (D-MENU-4).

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
   (D-S5-19, 22). Saturn race panel + countdown on main
   (D-HUD-1). Saturn boots on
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
Last recorded green (2026-12-21 11:39, saturn-race-hud 16e2298): PC build +
ctest 1/1, Saturn build, runner 1, 2, 3, 4 same as the PC (D-HUD-1).
Before (2026-12-21 10:20, camera-switch): PC build + ctest
1/1 (new camera tests), Saturn build, runner 3, 4 and 7,C,M for all
cameras on both circuits same as the PC (D-CAMSW-4). Before (2026-12-20 23:55, prerace-menus 8ad40d2): PC build +
ctest 1/1 (20 suites), Saturn build, runner 3, 4, 6,3,0,0 and 6,3,2,1 same
as the PC. Before (2026-12-20 20:07, main 0843508): PC build +
ctest 1/1, Saturn build (normal disc), runner commands 3 and 4 same as the
PC. Before, on the branch: PC build +
ctest 1/1, Saturn build, runner commands 2, 3, 4, 5 and 5,6 same as the PC.
Before (2026-12-20 17:20, main eb1dda2, Windows + Saturn): build
OK, ctest 1/1 passed; circuit v1 race hash af11e9c7; figure-8 race hash
ab1c62d3 at tick 3921. Same hashes as the Linux container.

## Next action
Buggy: the owner drives it (PC: build/vrx.exe sidewinder, or "buggy" on
the other circuits; Saturn: menu, fourth car) and says what to tune
(table in engine/physics/vrx_car_params.c, docs/physics.md) or whether to
run the full checklist / merge. Task 8 waits for the owner.
Before that:
Sidewinder: the owner drives it (PC: build/vrx.exe sidewinder; Saturn:
menu, third circuit) and says whether to merge. Tuning ideas if asked:
feature heights in tools/gen_track_sidewinder.py, then regenerate.
Before that:
NO ACTIVE TASK. Race HUD and camera switch are on main and pushed. Open:
figure-8 top-down view is the tightest on the Saturn (31.7 ms avg);
figure-8 six-car start worst picture 35.4 ms. Start none without a directive.

## Handoff prompt
Read memory/PROTOCOL.md and follow it. memory/ is the authoritative record
of this project's progress, not this conversation. AGENTS.md says which
profile you are.
1. Read memory/CURRENT_STATE.md, the memory/DECISIONS.md index, then only
   the decisions file the task cites (menus.md for the menus).
2. Verify reality on main (git log, git status; PC build + ctest; Saturn
   build + runner command 6,3,2,1).
3. NO ACTIVE TASK. Buggy work (decisions/buggy.md) is on branch
   buggy-offroad, waiting for the owner's drive. No merge or push of main
   without the owner's word;
   no extra tests when merging (D-HUD-2). Cameras:
   memory/decisions/topdown.md (D-TOP-1..2, D-CAMSW-1..4).
