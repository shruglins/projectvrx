# Decisions - close top-down follow camera (owner task 2026-12-21)

Not an S5 slice: an owner experiment ("explore the possibility to make the
game feel similar to super offroad or super woden gp"; two cameras, PC
only, one agent each). This file is the Super Woden GP one: top-down, a bit
closer, following the car. The whole-circuit static camera (Super Off Road)
is another thread, branch topdown-circuit-camera. Branch
topdown-follow-camera, worktree .worktrees/topdown-follow-camera, from
local main 039e267.

## D-TOP-1 - Close top-down follow camera on the PC (2026-12-21 01:11) - by: claude

- New engine/graphics/vrx_camera_top.c/.h, float only (no Saturn code):
  34 m from the point it centres on, 58 degrees down (about 29 m up), so
  about 60 m of ground across the picture. The point leads the car by
  0.45 s of its velocity (at most 14 m) and follows it at rate 4/s; the
  height follows at 3/s. Snaps on reset or teleport like the chase camera.
- Two ways to turn: FIXED (north up, the view never turns; Super Woden GP
  does this) and ROTATE (the view turns with the car, critically damped at
  3 rad/s, the nose points up). FIXED is the default top view: steering
  stays screen-relative to the world and the road reads like a map;
  ROTATE is kept as the option to compare.
- PC: T cycles chase -> top fixed -> top rotate; "--camera=top" or
  "--camera=top-rotate" starts on one. tools/camera_preview.c: 6th
  argument 1 or 2 draws the top camera.
- Renderer (vrx_render.c), only when the view looks more than 44 degrees
  down ("steep"; the chase and follow cameras never do): the ground quad is
  not drawn (the backdrop is all ground colour then, and the huge quad
  overflowed small3dlib's S3L_triangleWinding: "45874 * 57351"), the road
  goes through the existing wrap cull on every circuit, and cars behind the
  camera are not culled (the steep view shows ground behind it).
- Visual only: vrx_tests output identical to main, line for line (race
  hashes 873d4c00 and b59f2d76, picture tests 15430 wrong pixels as before).
- Known: under the figure 8's bridge the deck hides the cars from above;
  not handled (Super Woden GP-like games fade or cut the roof). Not driven
  with the keyboard by an agent: the owner's check.

---

## Whole-circuit top-down camera (PC experiment, other thread)

Owner task 2026-12-21 00:59: explore a fixed camera that shows the whole
circuit at once, like Super Off Road, on both circuits, PC only, switchable
to compare with the chase camera. (A closer follow top-down camera like
Super Woden GP is a separate branch and thread.)
Branch: topdown-circuit-camera (from local main 039e267). Not merged.

## D-TOP-2 (2026-12-21 03:32, by: claude) - the whole-circuit view (written as D-TOP-1 on its branch; renumbered at the merge, D-CAMSW-1)
Decision: new module engine/graphics/vrx_overview_camera.{c,h}. It fits
one fixed look-at camera to the loaded track once per circuit: every
segment's road edge plus barrier, at road and wall-top height, projected
with the renderer's own transform; distance and sideways shift iterate
until the circuit fills columns 16..624 and rows 72..400 (clear of the race
panel above and the HUD below). The long side of the circuit runs across
the screen. Two styles: TILTED (looks down 62 deg from the south, walls and
the bridge read as 3D, closest to Super Off Road) and STRAIGHT (89.5 deg, a
flat map). PC: V cycles chase -> circuit (tilted) -> map -> chase;
--camera=chase|circuit|map picks the start view. A yellow "YOU" pointer
is drawn over the player's car in both overhead views (cars are ~8 px).
Steering stays car-relative (left = turn left from the driver's seat), as
in Super Off Road; screen-relative steering is an option if the owner
finds it confusing when driving down the screen.
Render core change: the model-level car cull now uses the full 3D forward
(pitch counts); before, cars behind the camera's ground position were
dropped, which a camera looking down would hit. Same result for the chase
camera's cases; tests unchanged.
Rationale: the chase camera and the render core stay as they were; the new
camera is one file the platform picks, so the follow top-down branch
does not touch the same code. Physics and race untouched: ctest 1/1
(race pins af11e9c7 / ab1c62d3 and determinism hashes) passes.
Checks: tools/overview_shot.c (probe, not in the build; delete once the
camera is decided) renders chase / circuit / map pictures headless at a
given tick with the determinism autopilot driving the player.

---

## Both cameras merged, one camera key, on the Saturn too (owner 2026-12-21)

Owner: "i like both cameras (top down and whole circuit). Can we merge both
into main and have a button/key in the game in order to switch cameras?
Also: add this into the saturn build". Branch camera-switch (worktree
.worktrees/camera-switch) from local main 039e267: merges of
topdown-follow-camera and topdown-circuit-camera, then the work below.

## D-CAMSW-1 (2026-12-21 10:23, by: claude) - one list, one key
engine/graphics/vrx_camera_mode.c/.h: chase, top (north up), top-rotate,
circuit (tilted whole circuit), map; the same list on both platforms. PC:
V cycles it (T is gone), --camera=<name> starts on one. Saturn: L alone,
on release; L held with R or Z stays the determinism check and does not
switch. The map view (from topdown-circuit-camera) is kept in the list.
The whole-circuit branch's D-TOP-1 is renumbered D-TOP-2 (two branches
had used the same number). Render core: the pitch-aware car cull of D-TOP-2
replaces the "no behind test when steep" of D-TOP-1 (it covers both).

## D-CAMSW-2 (2026-12-21 10:23, by: claude) - top-down camera on the Saturn
vrx_camera_top_fx.c/.h: the D-TOP-1 camera in fixed point, same constants;
test: within 1.1 mm and 0.005 deg of the float one over the scripted run
and a lap. vrx_view.steep (pitch over 44 deg): object and road-mark culls
use vrx_view_steep_visible (field across and rows, pitch included) instead
of the level-camera test, which dropped things below and behind; the
chase camera's lists are unchanged (pinned list test passes). Horizon
straight down = no sky. Road marks under the top camera start 10 segments
behind the car.

## D-CAMSW-3 (2026-12-21 10:23, by: claude) - whole circuit on the Saturn
vrx_overview_fx.c/.h: the D-TOP-2 fit in fixed point, to a band given by
the caller (Saturn: columns 5%..95%, rows 14..196 between the name line and
the HUD panel); test: within 6 mm of the float fit with the PC band. A
yellow arrow over the player's car replaces the PC's "YOU". The fit takes
0.13 s (test circuit) / 0.23 s (figure 8): once per race and style, on the
first switch to that view (one late picture), cached after.

## D-CAMSW-4 (2026-12-21 10:23, by: claude) - Saturn cost and checks
Whole circuit first cost 43.5 ms avg on the figure 8 (208 late of 347):
far level of detail when vrx_view.far (set by the caller for the circuit
and map views): cars as one roof quad, trees as one crown square, barrier
panels in pairs everywhere; road marks not drawn (under a pixel).
SAT_VIDEO_MAX_QUADS 700 -> 1400 (the full-detail view needed 903).
Runner command 7,C,M = the 15 s six-car race on circuit C with camera M.
Results (normal disc, avg / worst ms, late pictures in 15 s); race hash the
same as the PC in all ten runs:
  test circuit: chase 22.1/25.8 0, top 23.9/27.2 0, top-rotate 25.0/27.2 0,
  circuit 15.3/17.3 0, map 15.7/17.7 0.
  figure 8: chase 27.3/34.1 0, top 31.7/35.2 1, top-rotate 31.2/34.5 0,
  circuit 27.2/29.0 0, map 27.6/29.4 0.
Known: under the figure 8's bridge the deck hides cars from above (as
D-TOP-1). Top-down on the figure 8 is the tightest (1 late picture).
