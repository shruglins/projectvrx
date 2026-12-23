# Decisions - large scenery on the asphalt circuits (owner task, 2026-12-22)

## D-SCN-1 - What, and how it is stored (2026-12-22 23:21) - by: owner (brief, "implement them, all full"), claude

- Owner's brief: test circuit bleachers and a stadium feeling; Trial
  Mountain mountains around it, some barriers turned into rock; Maple Valley
  buildings. Chosen from a 3D viewer, the full version of all three.
- Test circuit: roofed main stand, bleachers on the back straight and in
  both curves, 4 floodlights, 2 boards (36 props, 378 faces, 18 trees out).
  Trial Mountain: 11 rock walls, a rock tunnel over the road, a ring of
  mountains (125 props, 709 faces); rock stands in for 359 barrier posts,
  40 trees out. Maple Valley: pits, church, houses, barns, shops, water
  tower (34 props, 338 faces, 24 trees out), trees in five autumn colours.
- Looks only: physics never reads it. The barrier the car hits is where it
  was; rock starts at that line. Race pins unchanged.
- tools/gen_props.py writes engine/world/props_<circuit>.c/.h (edit the
  script). It asks tools/track_geom.c where the engine puts road, posts and
  trees: build that again and run the script after changing a circuit.
- Format (engine/world/vrx_props.h): props of up to 32 shared corners, int16
  cm from the prop's centre; indexed faces with normal, colour word (shade
  baked in) and near/distant flags, in drawing order. Shared corners are
  what makes it cheap on the Saturn, agreed with branch saturn-faster-drawing.
- The painted far mountain range of the viewer is not in: it belongs on the
  VDP2 sky picture (branch saturn-sky-background).

## D-SCN-2 - Drawing without a depth buffer (2026-12-23 02:51) - by: claude

- A prop is drawn as if it stood at its far end. Anything between its near
  and far depth that it can hide (vrx_prop_hides: camera and thing not both
  beyond the same side of its rectangle) moves behind it. The same rule
  places it before or after the player's car. Mountains first of all.
- Tunnels are left out in the steep views, or they would hide the road.
- Rock faces whose corners are not in one plane are two triangles: seen edge
  on, a twisted quad folds over itself and leaves a hole. Rock sections
  inside a bend are shortened where they would cross.
- PC: the same faces, clipped to the view before small3dlib, which wraps or
  drops large ones.
- Replay cameras stand on top of a stand or rock they would be inside, and
  no longer count what a prop hides.

## D-SCN-3 - Checks (2026-12-23 02:51) - by: claude

- In a Linux container, gcc: all test suites pass, also with the address
  and undefined behaviour sanitizers for the picture, replay and scenery
  tests. The picture test now covers the test circuit and the shades: PC and
  Saturn pictures of a lap differ in 0.02, 0.08 and 0.11 % of pixels.
- Quads in a picture, at most (test driver's lap, a picture every 90
  ticks): 410 test circuit, 800 Trial Mountain, 832 Maple Valley. Whole
  circuit views 417 to 773, of 1400.
- Tables and code add about 52 KB to the Saturn program (measured with
  another SH compiler), of about 105 KB free.
- Built on the owner's PC 2026-12-23 (b244a2d): PC build without warnings,
  ctest, 8 s launch of Trial Mountain; Saturn disc boots to the menu in Ymir,
  52,254 bytes free (979,938 of 1,032,192 used; 109,054 free before).
  NOT checked: a race on the Saturn, its frame times.
