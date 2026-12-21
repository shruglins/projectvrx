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
