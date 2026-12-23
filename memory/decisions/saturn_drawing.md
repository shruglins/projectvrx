# Decisions - faster Saturn drawing (owner task 2026-12-22)

Branch saturn-faster-drawing, from main 9c139f5. Owner: "yes, start 1 and 2
on a branch, wait for 3d scenery thread to end and then improve it with 3".
The investigation before it: the CPU is the limit, not the polygons of VDP1.
Nearly all the time goes into the work around each quad (about 61 us), most
of it turning corners into view space.

## D-SFD-1 - Same picture with less work (2026-12-23 02:46) - by: claude

- vrx_quads.c: the hardware division runs beside the outcode tests, one look
  accepts a corner inside the picture, points of a local frame go through one
  3 x 4 matrix with mac.l (hooks in fx32.h, Saturn versions in sat_div.h).
- Road stretches of 16 segments and fence groups of 16 posts have a centre
  and a reach; the ones out of view are left out with one test. A road piece
  whose marks are in the marks' window is never left out: a mark may start
  out of view and end in view.
- A wheel projects only the corners of faces that show. vrx_quad is 20 bytes
  so that the corners go to VDP1's commands as four words.
- Every quad list stays the same. Compared with 9c139f5 on all six circuits,
  150 s, seven cameras (chase, back, two top-down, two whole-circuit, TV), at
  320 and 352 pixels: same hashes.

## D-SFD-2 - The second CPU draws the cars (2026-12-23 02:46) - by: claude

- Its job is the cars of the picture first, then the ticks. First, and not
  after the physics as proposed, so the first CPU never waits for the physics
  to finish a picture; it waits only if the cars take longer than road and
  scenery.
- vrx_cars_apart (vrx_object_quads.h): the first CPU decides which cars show
  before the job starts and notes the gaps for them in its list; both lists
  are joined in the VDP1 command table. Test "quads: cars drawn apart".
- Without a job (driven laps, the last picture) one CPU does both.
- SH-2 simulator in the container, not the Saturn: six cars, first 3 s,
  average ms of drawing on the first CPU, before / D-SFD-1 / D-SFD-2: test
  22.7 / 18.5 / 10.3, figure 8 31.6 / 26.2 / 18.1, Sidewinder 27.1 / 22.7 /
  13.5, Maple 30.8 / 24.5 / 16.4, Trial 30.7 / 24.2 / 16.0, Big Dukes 24.6 /
  19.6 / 10.4. The third number is the second less the cars, without what
  the two CPUs cost each other on the bus.

## D-SFD-3 - The large scenery through the fast routine (2026-12-23 02:54) - by: claude

- asphalt-scenery (b244a2d, D-SCN-1..3) merged into this branch. Its pieces
  already share corners; vrx_prop_quads.c now takes them through
  vrx_frame_point, with the axes per centimetre set once for a picture
  (vrx_frame_set_cm, vrx_frame_move). Only corners of faces that show, as
  before: a piece has 1 to 4 such faces, so all corners at once would cost
  more.
- vrx_prop_watch: what "does this piece hide that point" needs of the camera
  is worked out once per piece and picture. Same answers.
- Same quads in the same order as the scenery branch, in the chase and TV
  views; corners differ by rounding (up to a pixel).
- Simulator, six cars, first 3 s, first CPU's drawing with the scenery:
  test 13.5 ms, Maple 20.1, Trial 20.5. Main without the scenery: 22.7, 30.8,
  30.7.

## D-SFD-4 - Built and run on the owner's PC (2026-12-23 09:25) - by: claude

- d734879: PC build and ctest green, 8 s launch. Saturn disc
  C:/Users/admin/tools/saturn-builds/saturn-faster-drawing/vrx.cue, text
  385,366, bss 613,280, about 33,400 bytes free (scenery branch 52,200, career
  build 109,000): the next large addition needs room made first.
- Ymir, six cars, Trial Mountain with the scenery, 10 s, chase, twice: 301
  pictures, 0 late, 0 quads dropped. First CPU 20.0 ms on average, 27.6 worst
  (picture 1). Second CPU 18.9 / 19.7. VDP1 3.3 / 5.8. Its stack 2,376 bytes.
  Pictures right: cars, road, fences, mountains. Not run: other circuits,
  menus, replay and other cameras with this disc.

## D-SFD-5 - Combined with night, rain and sky (2026-12-23 11:05) - by: claude

- Main 2373071 merged in. Main had meanwhile got its own test for road
  stretches and fences out of view (D-NGT-6): that one is kept, the stretches
  and fence groups of D-SFD-1 are gone.
- Which lights reach what is drawn next was one global; with two CPUs drawing
  at once each needs its own, so it is now a bit mask in the quad list
  (vrx_quad_list lights). The lights themselves are worked out before the
  second CPU starts (sat_game.c picture_prepare) and only read after that.
- Compared with main 2373071 in a container: six circuits, 40 s, seven
  cameras, day and night. Same colours and same light; corners at most one
  pixel off by rounding, on the circuits with scenery only. Two pictures of
  19,000 differ in more: one quad more or less at the edge of the picture, and
  the order of far things in one map view. Cars drawn apart: the same.
- On the owner's PC (b92dd17): PC build without warnings, ctest green, 8 s
  launch on Maple Valley. Saturn disc: text 395,040, 32,556 bytes of high work
  RAM free; the linker warns "dot moved backwards before sat_lwram".
- Ymir, Maple Valley at night, six cars, chase, 10 s: 301 pictures, 0 late, 0
  dropped. First CPU 23.8 ms on average, 28.7 worst (picture 1). Second CPU
  18.4 / 22.1, stack 2,392 bytes. VDP1 2.5 / 5.1. Pictures right: cars, tail
  lights, beams on road and grass, barriers, village, stars. The first try
  stopped at the CD player screen while another Ymir was open; the second
  booted. Not seen: lamp posts (the run did not reach them), rain, menus,
  other circuits and cameras with this disc.

## D-SFD-6 - Merged to main; shared-corner meshes stay the next step (owner) (2026-12-23 11:10) - by: claude

- Owner: "merge it to main, keep third point in backlog and remember it if we
  need to do future improvements to keep 30fps target". Read as point 3 of the
  frame-time report (https://claude.ai/artifact/3wMZhVALqiMHCC31ZQUa2o): fixed
  meshes with shared corners. Merged without new tests (D-HUD-2).
- Done so far: only the large scenery (vrx_props, vrx_prop_quads.c).
- Backlog, first thing to try when a Saturn picture no longer fits in 33 ms:
  road, fences, trees and gantry as fixed pieces with shared corners through
  vrx_frame_point (or vrx_frame_set_cm + vrx_frame_move), skipped whole when
  out of view. On the test mesh a polygon cost about 13 us against about 60
  before D-SFD-1. Night light at the road's corners must keep working (D-NGT-3).
- New scenery is always made this way.
- Not done either, point 4 of the report: a simple far model for opponents and
  a coarser distant road. It changes the picture a little; gain not measured.
