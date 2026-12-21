# Decisions - whole-circuit top-down camera (PC experiment)

Owner task 2026-12-21 00:59: explore a fixed camera that shows the whole
circuit at once, like Super Off Road, on both circuits, PC only, switchable
to compare with the chase camera. (A closer follow top-down camera like
Super Woden GP is a separate branch and thread.)
Branch: topdown-circuit-camera (from local main 039e267). Not merged.

## D-TOP-1 (2026-12-21 03:32, by: claude) - the whole-circuit view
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
