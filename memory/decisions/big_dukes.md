# Decisions - Big Dukes arena circuit (owner task, 2026-12-22)

## D-BD-1 - The circuit (2026-12-22 00:43) - by: owner (brief), claude (numbers)

- Owner: "let's add one more offroad circuit to the game, use the
  screenshot as reference. do not add a water zone ... just add the usual
  dirt/mud". Circuit id 3 (VRX_CIRCUIT_BIG_DUKES), fourth menu square; PC
  argument "bigdukes" or "3"; buggies only, off-road marks (kind 2).
- tools/gen_track_big_dukes.py writes engine/world/track_big_dukes.c
  (edit the script): 64 control points = 1024 segments, lap 476 m, width
  10 m, barrier 1 m. Driving direction is a guess: the picture does not
  show it.
- The two roads cross at the SAME level (no bridge, as in the picture).
  Both are level and mud there, so the overlap has one height and colour.
  vrx_scenery already drops posts that stand on another road at the same
  level, so the barriers open. The physics barrier of the road being driven
  still runs across the gap: a car cannot turn into the other road.
- Terrain (11 features): 1.3 m ramp and 0.9 m far bank on the long lane,
  0.8 m ramp and 0.6 m bank on the short one; mounds in the right hairpin
  and three on the left lane; three pairs of 0.6 m humps on the top
  straight (staggered side by side in the picture, one after the other
  here: features span the road).
- Pin: 15 s six-car start 104bf7cd (runner command 7,3,0). One lap, test
  driver: tick 5326, six finishers (tests/test_big_dukes.c, suite 22).
- Checked: PC build, ctest, PC launch, Saturn disc built, its menu seen in
  Ymir. NOT checked (testing rule): racing it on the Saturn, its frame
  times there, the Saturn's draw order at the crossing.
