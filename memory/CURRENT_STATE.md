# CURRENT_STATE - Project VRX

Last updated: 2026-12-24 14:11
Last session by: claude (smaller car shadows, branch smaller-car-shadow)
SMALLER CAR SHADOWS (owner task 2026-12-24, D-SHD-3, decisions/shadows.md):
the medium of four sizes, 24 cm beyond the wheels at the sides, 92 at the ends
(buggy 55). Branch smaller-car-shadow d6fed5e, merged into local main by merge
commit 27cd304 2026-12-24 14:10 (owner: "merge to main and do a saturn build with
all thats merged now"); main not pushed. On the branch, before the countersteer
room was in: PC build + 303 tests + 8 s launch green, Saturn build 93,288 bytes
of high work RAM free. Shadow not looked at on screen by an agent, disc not run.
PC: .worktrees/smaller-car-shadow/build/vrx.exe. Saturn disc of all of main:
C:/Users/admin/tools/saturn-builds/main-<hash of the commit with this entry>.
COUNTERSTEER ROOM (owner task 2026-12-24, D-CST-1..2, decisions/countersteer.md):
the front wheels follow the slide up to 25 deg when countersteering (35 was too easy). Branch
countersteer-room from main 696379c, merged into local main by fast-forward
2026-12-24 14:09 (owner: "merge to main"); main not pushed.
Local main 622f81b merged in (3fa3069), 25 deg in b96ed8e. 2026-12-24 14:04 on the
owner's PC: PC build + ctest + 8 s launch green, Saturn build 92,584 bytes of
high work RAM free, disc not run. PC: .worktrees/countersteer-room/build/vrx.exe.
Saturn: C:/Users/admin/tools/saturn-builds/countersteer-room/vrx.cue.
FINER SALOONS (owner task 2026-12-23, D-CAR-9..10, decisions/cars.md): all
three saloons with 75 to 80 body polygons. Branch saloon-car-detail fd435dc,
merged into local main by merge commit 4b94596 2026-12-23 23:53 (owner: "merge it to
main"); main not pushed. PC build + ctest + launch green, Saturn build 93,288
bytes of high work RAM free, disc not run, Saturn frame times not measured.
PC: .worktrees/saloon-car-detail/build/vrx.exe. Saturn:
C:/Users/admin/tools/saturn-builds/saloon-car-detail/vrx.cue.
CONTROLS LIST (owner task 2026-12-23, D-OPT-4, decisions/options.md): CONTROLS
in the options lists what each key (PC) or button (Saturn) does in a race.
Branch controls-viewer 6b631e4, local main 0dd05ce merged in; merged into local
main by fast-forward 2026-12-23 17:46 (owner: "you can merge it to main once you
finish"); main pushed 2026-12-23 18:12. PC build + 303 tests + 8 s launch green, Saturn build
97,544 bytes of high work RAM free, both screens seen in Ymir.
PC: .worktrees/controls-viewer/build/vrx.exe. Saturn:
C:/Users/admin/tools/saturn-builds/controls-viewer/vrx.cue.
SATURN FEATURES (owner task 2026-12-23, D-LOW-1, D-SFT-1..6,
decisions/saturn_features.md): all seven features on the Saturn too, on branch
saturn-features dcad64c (from seven-features 97366a5; same worktree). Merged
into local main by fast-forward 2026-12-23 17:29 (owner: "merge to main"); main pushed 2026-12-23 18:12. PC build + 303 tests + launch green, Saturn build 97,544
bytes of high work RAM free, every part seen in Ymir; nothing tried with a pad.
Next: the owner tests; then split screen speed if asked. Saturn:
C:/Users/admin/tools/saturn-builds/saturn-features/vrx.cue.
SEVEN FEATURES (owner task 2026-12-23, D-ALL-1..3, decisions/seven_features.md):
time trial with ghost, records, split screen, reversed circuits in the career,
manual gears, shadows, intro/demo/podium. Seven branches merged on
seven-features, from local main 2126889; In main with saturn-features. PC
build + all tests + launches green, Saturn build 8,508 bytes of high work RAM
free, menu and 8 s race seen in Ymir. On the Saturn only the reversed career
races work; the rest is PC only. PC: .worktrees/seven-features/build/vrx.exe.
Saturn: C:/Users/admin/tools/saturn-builds/seven-features/vrx.cue.
ARCADE HUD (owner task 2026-12-23, D-HUD-3, decisions/hud.md): branch
arcade-hud f90dfef, local main 297e7bd merged in (176b7db), then the large time
shows 0:00.00, not dashes, before the first timed lap (36afce1). Merged into
local main by fast-forward 2026-12-23 15:49 (owner: "looks very good, merge to
main"); main pushed 2026-12-23 18:12. PC build + all tests + 8 s launch green, Saturn build
16,588 bytes of high work RAM free, race start seen in Ymir at 352x240.
Not looked at: high-res, career damage line, red upshift.
PC: .worktrees/arcade-hud/build/vrx.exe. Saturn:
C:/Users/admin/tools/saturn-builds/arcade-hud/vrx.cue.
RED RACE IN HIGH-RES (owner report 2026-12-23, D-OPT-3, decisions/options.md):
branch saturn-high-res-red-fix ca1e9d5, merged into local main by fast-forward
2026-12-23 13:55 (owner: "merge to main"); main pushed 2026-12-23 18:12
A blank interrupt changed a product of the HUD, which painted over the
colour table. PC build + ctest + launch, Saturn build and 10 s high-res in Ymir
green. Saturn:
C:/Users/admin/tools/saturn-builds/saturn-high-res-red-fix/vrx.cue.
OPTIONS MENU (owner task 2026-12-23, D-OPT-1..2, decisions/options.md): branch
options-menu on top of pause-menu 3233851, both merged into local main by
fast-forward 2026-12-23 12:41 (owner: "good, merge these changes to main"); main
pushed 2026-12-23 12:55. OPTIONS on the main menu, HIGH-RES
on/off (off at first) = Saturn races in 704x480, saved on the Saturn.
PC build + ctest + 8 s launch green, Saturn build 23,820 bytes of high work
RAM free, short high-res races seen in Ymir, not on a real Saturn.
PC: build/vrx.exe. Saturn:
C:/Users/admin/tools/saturn-builds/options-menu/vrx.cue.
PAUSE MENU (owner task 2026-12-23, D-PAU-1, decisions/pause.md): branch
pause-menu 177793f from local main c566780, in main with options-menu.
START / Enter in a race: continue, restart, quit; quit in the career = last
place. PC build + ctest + 8 s launch and clean Saturn build green, 30,300
bytes of high work RAM free; the menu itself not seen on a screen yet.
Saturn:
C:/Users/admin/tools/saturn-builds/pause-menu/vrx.cue.
BUILDS FROM MAIN fbfb1e9 (2026-12-23 11:17, owner: fresh builds + push), everything
merged so far, no code fixes needed. Clean PC build + ctest + 8 s launch green;
clean Saturn build, 32,556 bytes of high work RAM free, disc not run.
PC: .worktrees/_menu_base/build/vrx.exe (SDL2d.dll beside it). Saturn:
C:/Users/admin/tools/saturn-builds/main-fbfb1e9/vrx.cue (needs vrx.iso and
audio-tracks beside it).
FASTER SATURN DRAWING (owner task 2026-12-22, D-SFD-1..6,
decisions/saturn_drawing.md): branch saturn-faster-drawing, local main 2373071
(scenery, night, rain, sky, brake lights) merged into it 2026-12-23. Same
picture with less work; the second CPU draws the cars, then runs the physics,
by day and at night. Merged into local main by fast-forward 2026-12-23 11:10
(owner: "merge it to main"); main pushed 2026-12-23 12:55.
Built and green on the PC and the Saturn, 10 s of Maple Valley at night in
Ymir: 0 late (D-SFD-5). PC: .worktrees/saturn-faster-drawing/build/vrx.exe.
Saturn: C:/Users/admin/tools/saturn-builds/saturn-faster-drawing/vrx.cue.
IF THE SATURN MISSES 30 PICTURES A SECOND AGAIN (owner): first road, fences,
trees and gantry as fixed meshes with shared corners, D-SFD-6.
LARGE SCENERY (owner task 2026-12-22, D-SCN-1..4, decisions/scenery.md):
stands on the test circuit, rock and mountains on Trial Mountain, village at
Maple Valley, PC and Saturn. Branch asphalt-scenery combined with main b9a6fa3
on asphalt-scenery-on-main, merged into local main by fast-forward
2026-12-23 10:55 (owner: "merge"); main pushed 2026-12-23 12:55.
Some Saturn tables moved to low work RAM: 42,256 bytes of high work RAM free.
PC: .worktrees/asphalt-scenery-on-main/build/vrx.exe. Saturn:
C:/Users/admin/tools/saturn-builds/asphalt-scenery-on-main/vrx.cue.
Not checked: Saturn frame times with it (D-SCN-4).
NIGHT RACES (owner task 2026-12-23, D-NGT-1..7, decisions/night.md): branch
night-races-headlights with main de7ac3a (rain, sky picture, brake lights)
merged in, merged into local main by fast-forward (owner: "great then merge to main").
main pushed 2026-12-23 10:44. Night races are dry. Checks and Saturn times: D-NGT-7.
PC: .worktrees/night-races/build/vrx.exe. Saturn (37,612 bytes free):
C:/Users/admin/tools/saturn-builds/night-races/vrx.cue.
RAIN (owner task 2026-12-22, D-RAIN-1..9, decisions/rain.md): branch
rain-weather, merged into local main by fast-forward 2026-12-23 10:18 (owner:
"merge"); main pushed 2026-12-23 10:44. Grip, colours, menus,
career draw, replay, sound, PC streaks and the Saturn's rain layer are
written. Built and green on the PC and the Saturn (95,908 bytes free), seen in
Ymir. The sky is grey in rain. PC: .worktrees/rain-weather/build/vrx.exe.
Saturn: C:/Users/admin/tools/saturn-builds/rain-weather/vrx.cue.
SATURN SKY (owner task 2026-12-22, D-SKY-1..2, decisions/sky.md): branch
saturn-sky-background (code cb55ea2, 8cbb823), merged into local main by a merge
commit 2026-12-23 00:27 (owner: "merge"); main pushed 2026-12-23 10:44. Not built together with
the brake lights yet. A sky picture with clouds behind the race on the VDP2; the PC keeps the
plain sky. 105,566 bytes free on the branch. Seen in Ymir, not on a real Saturn.
Saturn: C:/Users/admin/tools/saturn-builds/saturn-sky/vrx.cue.
PC: .worktrees/saturn-sky/build/vrx.exe.
BRAKE LIGHTS (owner task 2026-12-23, D-BRK-1..2, decisions/brake_lights.md):
branch brake-lights f6812ce, merged into local main by fast-forward
2026-12-23 00:26 (owner: "merge"); main pushed 2026-12-23 10:44. PC build + ctest + 8 s
launch and Saturn build green before the merge; lights not checked on screen
by an agent, disc not run. PC: .worktrees/brake-lights/build/vrx.exe. Saturn
(108,554 bytes free): C:/Users/admin/tools/saturn-builds/brake-lights/vrx.cue.
CAREER FEEDBACK (owner task 2026-12-22, D-CRR-7..13): branch career-feedback
on top of career-mode c739b74, merged into local main by fast-forward
2026-12-22 23:54 (owner: "it's great, merge to main"); main pushed 2026-12-23 00:00. Reverse,
brakes upgrade, on to the result after 5 s, look back, replay with TV cameras,
music. PC: .worktrees/career-mode/build/vrx.exe. Saturn (109,054 bytes free):
C:/Users/admin/tools/saturn-builds/career-feedback/vrx.cue.
CAREER MODE (owner task 2026-12-22, D-CRR-1..6, decisions/career.md):
branch career-mode from local main c3c7434, in main with career-feedback. Three
forks of one session worked in parallel (physics, Saturn, rules + screens).
Balance numbers: top of engine/career/vrx_career.c. Built on this PC
(D-CRR-6): PC build + ctest + 8 s launch, Saturn disc 142,801 bytes free,
menu and save checked in Ymir. The Saturn save now uses YAUL's bup.h.
PC: .worktrees/career-mode/build/vrx.exe. Saturn:
C:/Users/admin/tools/saturn-builds/career-mode/vrx.cue + vrx.iso.
Not checked: career screens and races on the Saturn. Owner's drive next.
BUILDS FROM MAIN 8a9ee4a (2026-12-22, owner: "build"), sound + all six
circuits, no code fixes needed. PC: .worktrees/_menu_base/build/vrx.exe
(SDL2d.dll beside it). Saturn: C:/Users/admin/tools/saturn-builds/main-sound/
vrx.cue + vrx.iso. Saturn text 275,296, data 160, bss 563,552 = 839,008 of
1,032,192 bytes, 193,184 free.
BIG DUKES (D-BD-1..2, decisions/big_dukes.md): sixth circuit, id 5,
branch big-dukes-offroad-circuit, merged with the asphalt circuits into
local main (owner: "merge to main"); main pushed 2026-12-23 00:00. Circuit menu is two
rows of three. Not raced on the Saturn yet.
ASPHALT CIRCUITS (D-ASP-1..4 in decisions/asphalt_circuits.md): Maple
Valley and Trial Mountain, branch add-maple-valley-trial-mountain from
local main ab8d39c, merged into local main by fast-forward 2026-12-22 21:42
(owner: "merge to main, feels great"); main pushed 2026-12-23 00:00. PC build
+ ctest green, PC launches, Saturn disc and menu fine. Saturn 7,3,0 (Maple
Valley, 15 s, six cars, chase): same as the PC, 4 late of 449 pictures, sound
loaded, 0 bad words. Trial Mountain not raced on the Saturn yet. The main checkout is on this branch.
SOUND (owner task 2026-12-21/22, D-SND-1..9 in decisions/sound.md): branch
saturn-sound-effects 327d815, merged into local main 2026-12-22 21:50 by merge commit
1913c9f (owner: "merge"); main pushed 2026-12-23 00:00. No build or tests on the merge
(D-HUD-2); built together afterwards, see BUILDS FROM MAIN.
Lower engines; sounds play on the PC (SDL) and the Saturn (SCSP written by
the SH-2). Effects other than the engines are placeholders to revisit.
Saturn samples come from SOUND.BIN on the disc (D-SND-9). Checked: PC build
+ 8 s launch (19d5d4f), Saturn build (223 KB free), runner command 3 same as
the PC, 0 late. Nobody has listened to the Saturn disc yet: the owner's.
BUGGY (D-BUG-1..8, 20..21 in decisions/buggy.md): branch buggy-offroad
merged into local main 2026-12-21 21:55 by a merge commit (main had the
docs commit 6ca3d20 beside it; owner: "commit and merge to main"); main
pushed 2026-12-23 00:00 (owner: "push"). No tests on the merge (D-HUD-2).
Per-car parameter table (saloons bit for bit as before), buggy physics,
landing assist, buggy model (soft top), fourth car in the menus with
circuits greyed per car (Sidewinder = buggy only), six buggies on the
Sidewinder with their own pace, chase cameras ease their height on jumps,
opponent buggies jump on a spring model (D-BUG-8). Sidewinder pins:
race start 5d9597c8, lap 4981 e4a30711. Task 8 of the buggy list not
done (owner: "don't do 8 for now"). Last green: buggy-offroad 116ebe2,
PC build + ctest, Saturn 7,2,0 same as the PC, 0 late.
Working tree: clean on main (.worktrees/_menu_base); the main checkout
still has ?? patch_context_tool.py (carry-over 2).
Branch: main was origin/main before the buggy merge. offroad-road-marks (Sidewinder D-SW-1..9,
off-road marks D-OFFM-1..3) merged by fast-forward c42a8bb -> 6598c1f and
pushed 2026-12-21 16:31 (owner: "merge the offroad-road-marks and push it
to github"). Then docs brought up to date (branch docs-s4-s5-status,
merged and pushed). A git stash holds the dropped car-hiding change
(D-SW-9); leave it.
Active profile for next session: owner picks - see AGENTS.md.
NO ACTIVE TASK.

## Where we are
The record of what is done now lives in the docs, not here:
- ROADMAP.md: S4 and S5 status and the decision log.
- docs/tasks/S4_saturn_port.md: S4-1..8 done, "Since S4-8" (352x240,
  physics on the second SH-2, latest Saturn times).
- docs/tasks/S5_racing_features.md: S5-1..5, 7, 8 and "Done beside the
  outline" (cars, cameras, menus, road marks, Saturn HUD, Sidewinder,
  off-road marks, circuit button, D-SW-9).
- docs/saturn_build.md: Saturn build, runner commands, pad buttons.

Open (owner decides what is next):
- S4-9 real Saturn through the SAROO; PAL.
- S5-6 tuning settings; better placeholder sounds; race modes (D-S5-12); bump system
  (D-S5-25, ask the owner what feels wrong first).
- Cosmetic car damage: backlog, ideas and open question in the S5 doc.
- Figure 8 six-car start on the Saturn: 5 late pictures of 448 with the
  off-road marks (D-OFFM-3). Keep, thin its marks, or four cars there.
- Tunnel lamps (D-OFFM-1) not done.
- S6 (32X) not started.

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
7. Ground-quad artifact (D-S3-30): hidden while scenery is on.
8. Spec 14 lists gamepad input; only the keyboard exists on the PC.
9. Reverse gear since D-CRR-8 (games only); barrier drive-away assist instead (D-S3-35).
10. Fresh build dir from Git Bash: -DCMAKE_RANLIB:INTERNAL=: (D-S4).
11. OWNER, not blocking: one game with two modes, or two games (D-S5-12).
12. Nothing has run on a real Saturn. Physics on the second CPU adds one
    picture of input delay (D-S5-33).
13. Linux container gcc 13 needs -Wno-type-limits (tests/test_render.c:107)
    and -lm for vrx_tests; main.c's POSIX path needs _POSIX_C_SOURCE.
14. Leftover worktrees in .worktrees/ (ignored through .git/info/exclude);
    most branches are merged into main and can be removed on the owner's word.

## Verification commands (this machine, Windows)
- Build:  "C:/Program Files/CMake/bin/cmake.exe" --build build
- Tests:  "C:/Program Files/CMake/bin/ctest.exe" --test-dir build
- Saturn: docs/saturn_build.md (build in WSL, then tools\saturn_run.ps1).
- Run app: build/vrx.exe (needs SDL2d.dll beside it; Q closes);
  arguments offroad / sidewinder / maple / trial / bigdukes pick a circuit, --no-menu skips the menus.
Last recorded green: main fbfb1e9, clean PC build + ctest + 8 s launch, Saturn
build, 2026-12-23 11:17. Before that: asphalt-scenery-on-main 30b6ce3, PC build + ctest +
8 s launches, Saturn menu and race start, 2026-12-23 10:55. Before that: brake-lights f6812ce, PC build + ctest + 8 s launch,
Saturn build, 2026-12-23 00:18. Before that: career-feedback, PC build + all tests + 8 s launch,
Saturn build, menu, runner 8,3,12, 2026-12-22 23:43. Before that: main 8a9ee4a, PC build + ctest + 8 s launch, Saturn
build + runner 7,3,0, 2026-12-22 21:56. Before that: offroad-road-marks 6598c1f, PC build + ctest (D-SW-9);
Saturn runner 7,2,0, 4 and 3 same as the PC (D-OFFM-3). The merge and the
docs update ran no tests (owner rule D-HUD-2).

## Next action
Countersteer room (25 deg) and smaller car shadows: done and in local main; push only on the owner's word.
The owner tries seven-features on the PC and the Saturn (D-ALL-3); merge into
main only on the owner's word. Then: which features to bring to the Saturn.
Arcade HUD is in local main, main pushed 2026-12-23 18:12; not looked at yet: high-res, career
damage line, red upshift.
No active task (the main
checkout is on that branch). The owner tried high-res in the emulator and had it merged;
open checks: D-OPT-2, D-PAU-1.
The owner's drive of the scenery. Not checked yet: D-SCN-4, D-NGT-7, D-RAIN-8.
Push main again only on the owner's word.

## Handoff prompt
Read memory/PROTOCOL.md and follow it. memory/ is the authoritative record
of this project's progress, not this conversation. AGENTS.md says which
profile you are.
1. Read memory/CURRENT_STATE.md, the memory/DECISIONS.md index, then only
   the decisions file the task cites; ROADMAP.md and the S4/S5 task docs
   hold what is done.
2. Verify reality on main (git log, git status; PC build + ctest).
3. No active task. No merge or push of main without the owner's word;
   no extra tests when merging (D-HUD-2).
