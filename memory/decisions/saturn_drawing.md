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

## D-SFD-3 - Shared corners for scenery (2026-12-23 02:46) - by: claude

- vrx_view_mesh_points: all corners of a mesh in whole centimetres at once,
  for the vrx_props meshes of the scenery branch. To be put into its drawing
  when that branch is ready.
