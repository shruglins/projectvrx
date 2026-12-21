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
