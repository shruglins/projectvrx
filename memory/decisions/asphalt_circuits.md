# Decisions - Maple Valley and Trial Mountain (owner task, 2026-12-21)

## D-ASP-1 - The two circuits (2026-12-22 00:46) - by: owner (request, maps), claude (numbers)

- Owner: "let's add two more asphalt circuits to the game, you can use these
  two images i share with you" (maps of Maple Valley and Trial Mountain).
- tools/gen_tracks_asphalt.py writes engine/world/track_maple_valley.c/.h
  and track_trial_mountain.c/.h from polygons laid over the maps, each corner
  with a radius. Edit the script, not the C files.
- 40 control points each (64 gave up to 1104 quads a picture), road 10 m.
  Maple Valley: lap 948 m, tightest radius 8.9 m, barrier 3 m from the edge
  (1 m on the bridge). Trial Mountain: lap 897 m, tightest 7.2 m, barrier
  4 m. About twice the test circuit: the maps' detail needs the length.
- Maple Valley's map crosses itself, so it has a bridge: 5 m high, straight
  ramps, steepest 13.8 %. Trial Mountain has two mild hills, 2.5 m and 2 m,
  steepest 4.1 %. Heights are my choice, the maps give none.
- Circuit ids 3 and 4, every car allowed; PC arguments maple / 3, trial / 4.

## D-ASP-2 - Asphalt road marks on relief (2026-12-22 00:46) - by: claude

- The test circuit's marks only worked on a flat road. On circuits with
  relief they are sized in metres and drawn the off-road way (D-OFFM-2), with
  a concrete bridge deck. 757 marks on Maple Valley, 697 on Trial Mountain;
  VRX_ROAD_MARKS_MAX 640 -> 800.

## D-ASP-3 - Circuit menu in two rows (2026-12-22 00:46) - by: claude

- Five squares, 3 + 2, up/down moves between rows. Circuits with more than
  24 control points draw one outline point per control point: with four the
  Saturn menu took 31 ms avg, 46.6 max (786 quads); now 13.4 avg, 28.7 max
  (264 quads).

## D-ASP-4 - Checks (2026-12-22 00:46) - by: claude

- Race start pins: Maple Valley fcf9f676, Trial Mountain e322a80f (PC only;
  not compared on the Saturn).
- tests/test_asphalt.c: layouts, one six-car lap with a saloon and the buggy.
  tests/test_quads.c: Saturn picture against the PC, up to 793 / 871 quads
  (the figure 8 allows 700), under 0.07 % of pixels wrong. Two pictures on
  each are spoiled by the PC's library wrapping a near car over the picture.
- vrx_tests.exe takes name filters ("quads:" "menu:"). Run in another order,
  three tests that expect a clear saturation flag can fail (vec3, trig, mat3
  sweeps); ctest runs everything in order.
- Done: PC build, ctest, launch of both circuits and the menu, Saturn disc,
  Saturn menu in Ymir (6,2,0,3). NOT done: a race on either circuit on the
  Saturn, so its frame rate and result there are unknown (owner's testing
  rule). More quads than the figure 8, which already runs late at times.

## D-ASP-5 - Accepted and merged (2026-12-22 21:42) - by: owner

- "merge to main, feels great". Fast-forward into local main, no tests on
  the merge (D-HUD-2), not pushed.
