# Decisions - Sidewinder arena circuit (owner task, 2026-12-21)

## D-SW-1 - The circuit (2026-12-21 13:28) - by: owner (brief), claude (numbers)

- Owner: "let's add a new offroad circuit based on the screenshot ... I'm
  interested in replicating both the shape but also the bumps, jumps, etc."
  (a screenshot of an arena dirt track called Sidewinder). Then: "yes,
  Saturn too".
- Route copied from the picture: the arena's outer lap with an S through
  the middle. Start on the bottom straight going east, left hairpin (R 12.5,
  mud), inner straight west, right hairpin (R 11), middle straight east,
  left hairpin (R 10), top straight west with a 7 m jog, slanted left lane
  south, bottom left corner, 28 m to the line (the grid stands there).
- tools/gen_track_sidewinder.py writes engine/world/track_sidewinder.c from
  a turtle path (it solves the two free straights so the loop closes):
  64 control points (the Saturn cap) = 1024 segments of 0.46 m; lap 467 m;
  width 10 m, barrier 1 m from the edge everywhere (the dividers are the
  double barriers between lanes); lanes at least 19.8 m apart. Edit the
  script, not the C file.
- Circuit id 2 (VRX_CIRCUIT_SIDEWINDER), the third menu square
  ("SIDEWINDER"); PC argument "sidewinder" or "2".

## D-SW-2 - Terrain features (2026-12-21 13:28) - by: claude

- Control points 7 m apart cannot carry whoops or a kicker, so the track
  takes a list of vrx_track_feature {start segment, segments, height, kind,
  humps} (vrx_track_init_features). After sampling, each feature raises the
  segment centres: MOUND h(1-cos 2pi x)/2, JUMP straight ramp to the lip at
  x = 0.75 then a drop to 0 over the last quarter, WHOOPS count humps. Then
  the tangents of the touched segments are rebuilt from their neighbours.
  Everything that reads segments (ground, mesh, scenery, lines) follows.
- Sidewinder: ridge 0.8 m and washboard (4 x 0.35 m) on the bottom straight,
  kickers 1.0 m and 1.2 m on the inner and middle straights, big hill 2.0 m
  over 18 m on the top straight, humps and ripples elsewhere (16 features).
  The sinusoidal roughness (D-S5-21, carry-over 14) is not used.

## D-SW-3 - Mud (2026-12-21 13:28) - by: claude

- VRX_SURFACE_MUD = 6, grip 0.50; colour VRX_COLOR_MUD (85, 62, 42) appended
  at the end of the palette. Two control points round the first hairpin.

## D-SW-4 - Saturn included (2026-12-21 13:28) - by: owner

- First built PC only; the owner then said "yes, Saturn too". The circuit
  is in the Saturn build and its menu.

## D-SW-5 - Bump stop on ground with relief (2026-12-21 13:28) - by: claude

- Found on the first race: landing on the washboard put a wheel mount below
  the ground; the wheel solve called that "no contact" and the car fell
  through the world (and the force sums saturated on the hard landings).
- Now, on relief circuits only (vrx_phys_suspension_solve_ground): a mount
  down to 1 m below the ground is still on the bump stop (in contact at
  SUS_MIN); the four loads together are scaled down to 20000 N at most so
  the force and moment sums stay inside Q16.16; after the positions are
  integrated, a car with a wheel on the stop is lifted so no mount is closer
  than SUS_MIN to the ground, and its vertical speed into the ground at that
  wheel is taken out (vrx_sim.c bump_stop; uses the ground of the solve, no
  extra search). The flat solve and vrx_phys_wheel_solve_ground keep the old
  "mount below ground = no contact".
- Circuit v1 (af11e9c7) and figure 8 (ab1c62d3, b59f2d76, 2f8b7392) results
  unchanged.

## D-SW-6 - Pins (2026-12-21 13:28) - by: claude

- 15 s six-car start (runner command 7,2,0): race 6d7a7acc
  (vrx_determinism_sidewinder_race_hash). One lap, six cars, test driver:
  tick 3903, hash eb6fa955; the body 0.9 m or more above the ground for 185
  ticks (tests/test_sidewinder.c, suite 21).

## D-SW-7 - Saturn picture and speed (2026-12-21 13:28) - by: claude

- First disc: 35.2 ms avg, 47.6 worst, 88 late at the six-car start; 866
  quads. The short segments gave a barrier post every 0.9 m and road pieces
  a third as long as elsewhere.
- Posts at least 2.5 m apart and tree candidates 9.5 m (by lap length per
  segment; older circuits keep their spacing); road pieces of 2 segments
  near the car on circuits whose segments are under 0.9 m (g_unit 2, cut
  into 4-segment blocks where they meet the raised stretch).
- Ymir 0.4.3, command 7,2,0: 451 pictures in 900 blanks, 0 late; avg 23.6
  ms, worst 29.8; road 5.7, objects 15.5; CPU 2 14.3 avg; quads max 471;
  same result as the PC. Command 4 (figure 8) unchanged: b59f2d76, 27.4 avg.
- Picture vs the PC depth buffer (tests/test_quads.c): 0.33 % of pixels
  differ (figure 8: under 0.2 %). Mostly cars and barrier tops beyond a hill
  crest that the Saturn draws over the hill (objects come after the road;
  only the big hill is the raised stretch), and the PC's earth banks beside
  humps. Bar set at 0.4 %. Not looked at in Ymir itself: the runner's
  window pictures came out black this session.

## D-SW-8 - Cars behind hill crests (2026-12-21 13:52) - by: claude

- Owner said "continue" after D-SW-7; taken as fixing the flaw left: on
  the Saturn a car just beyond a hill crest showed through the hill (cars
  are drawn after the road).
- vrx_object_quads.c crests_find: walks 256 segments of road ahead of the
  car (every 4th); a point that rises above all before it, as seen from
  the camera, and is the top (the road after it is lower) is a crest; the
  walk starts over where the road has turned 30 degrees. An opponent whose
  roof is lower than a nearer crest, within that crest's road and barrier
  width, is not drawn. Relief circuits without a bridge, chase views only
  (the figure 8 keeps its order).
- Barriers behind crests were hidden too at first: 1.3 ms a picture on the
  Saturn for about 2000 pixels over the test lap, dropped.
- Ymir 7,2,0: 24.4 ms avg (23.6 before), worst 30.6, 0 late, same as the
  PC; command 4 unchanged (b59f2d76). Suite 13: 26802 wrong pixels (26925
  before); the rest are thin lines at the road edges and the PC's earth
  banks.

## D-SW-9 - small3dlib sums in 64 bits (2026-12-21 15:37, written 16:32) - by: claude

- The PC crashed when triangles came right up to the camera (cars and road
  marks over the Sidewinder's jumps and humps): small3dlib's interpolation,
  perspective-correct barycentrics and winding sums overflowed 32 bits.
  Those sums are now 64-bit (third_party/small3dlib/small3dlib.h, 6598c1f).
  Same results wherever the 32-bit sums did not overflow; PC build + ctest
  green. The Saturn does not use small3dlib.
- A change hiding cars was tried with it and dropped (a test failed); it is
  in a git stash, "sw-4 car-hiding change".
- Merged to main with the Sidewinder and the off-road marks and pushed,
  2026-12-21 16:31 (owner: "merge the offroad-road-marks and push it").
