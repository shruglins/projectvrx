# Decisions - buggy and off-road handling (owner task 2026-12-21)

Entries are D-BUG-n. Saloon cars will not race the Sidewinder; the
opponents there are all buggies (owner, 2026-12-21). D-BUG-20 and up are
the buggy model (task buggy-4, branch buggy-model); lower numbers belong to
the parallel physics session.

## D-BUG-20 - The buggy model and its geometry (2026-12-21 17:39) - by: claude

- Model id VRX_CAR_BUGGY = 3, name "Buggy"; VRX_CAR_MODEL_COUNT is 4. The
  menus, the Saturn's pad Y, the PC's key M and the opponents' choice use
  the new VRX_CAR_SALOON_COUNT (3), so they behave as before. The buggy is
  reached only by the PC command line ("buggy" or --car=3; it then sits on
  the saloon physics: 0.45 m CoM, so the body is 5 cm low, and the 0.25 m
  saloon suspension is the buggy's bump stop, so the wheels are drawn
  tucked up, about 0.2 m off the ground) and by the tests and probes.
  Menu: task buggy-5.
- Reference: the owner's photo of a 1969 VW dune buggy (Meyers Manx
  style). Body space as the saloons'; ground at y = -0.50 at static ride
  (CoM 0.50 m: changed from 0.60 by the physics session, buggy-2, against
  rollovers; the whole body was moved up 0.10 m with it).
- Wheels (one table, g_buggy_wheels in vrx_car_models.c): mount
  (+-0.72, 0.00, +1.10 / -0.90), radius 0.30 / 0.36, half width 0.12 /
  0.15, static length 0.51 / 0.49, travel 0.24..0.78. Wheel centre drawn at
  mount.y - (length - radius); at static ride the tyres touch the ground
  within 1 cm.
- One accessor for the renderers: `void vrx_car_model_wheel(int id, int
  wheel, vrx_car_wheel_geom *out)` (mount, radius, half_width, sus_static,
  sus_min, sus_max). The saloons get exactly the old numbers
  (vrx_phys_wheel_mount_body, 0.30, 0.10, VRX_PHYS_SUS_MIN/MAX). Both
  renderers use it: add_wheel in vrx_object_quads.c (size, side visibility,
  normal factor, travel clamp, spin rate scaled by radius) and
  vrx_car_wheel_build / vrx_car_spin_build in vrx_render.c (sizes rounded
  to whole cm so the saloons stay 0.30f / 0.10f). After the merge with the
  per-car physics table, route vrx_car_model_wheel to that table.
- Shape (cm; vrx_car_models.c and tools/car_viewer): 7 convex parts, a new
  "buggy" layout (model.layout):
  tub |x| <= 55, z -155..175, y -20..38 (clearance 0.30 m), dark cockpit
  top; soft top over the tub (windscreen glass, black roof and rear, glass
  sides, 1.40 m high overall); bumper bar (light, "chrome") z 178..186,
  |x| <= 72; four triangle-profile fenders over the wheels, outside the
  tub (front x 55..87 peak y 25, rear x 55..89 peak y 38). Head lights on
  the front fenders, tail lights on the tub's rear slope. Length 3.41 m,
  width 1.78 m over the rear fenders (a bit wider than the reference
  1.6 m, so the fenders cover the 1.44 m track's wide rear tyres).
- Parts may now stand off the centre line (part_def.x) with their own
  inner side role (inner_role); VRX_CAR_MAX_PARTS 4 -> 8. Saloon data and
  pictures unchanged.
- Saturn order, no sorting: planes x = +-0.55 (tub sides) between the tub
  and top and the wheels and fenders; y = 0.38 between tub and top;
  z = 1.77 between the bumper and the rest; z = 0.10 between front and
  rear corners; each fender's bottom between it and its wheel. Wheels are
  drawn whole (no cut at a body side); their inner cap only when the
  camera is below the CoM (seen under the tub). At bump the wheel top
  enters its fender (like the saloons' wheels at bump).
- Hidden faces (role N, covered from every normal view): the rear
  fenders' and the (lowered) front fenders' inner sides, against the tub;
  the bumper's back slope and its ends (behind the nose and the front
  fenders from above).
- Tests: test_quads "buggy: convex and split by planes" (every plane above,
  wheels outside the tub and under their fenders, on the ground, saloon
  accessor values exact), "buggy: quads within the budget", "buggy: wheels
  drawn whole" (both rings at full half width, at the clamped suspension,
  static / bump / droop); test_render "render_buggy_wheels" (PC: tyres
  show from behind, suspension moves them). Saloon results bit-identical:
  race start quads f20dac06, car quads 24 behind / 33 all round, all
  suites pass.

## D-BUG-21 - Quads: open windscreen vs soft top (2026-12-21 17:39) - by: claude

- Counted by the test "buggy: quads within the budget": the game's chase
  camera (4.4 m behind, 1.45 m over the CoM, aiming 6 m ahead at 0.9 m);
  that camera swung up to 30 degrees round the car; all round at 7.5 m and
  2.8 m (the saloon test's ring, 15 degree steps); all round low (0.3 m).
  | | chase | swung 30 deg | all round | low |
  |---|---|---|---|---|
  | soft top | 26 | 33 | 39 | 40 |
  | open windscreen | 26 | 33 | 39 | 40 |
  Both tops show 2 faces from the chase view (roof + rear, or screen back
  + top edge) and the same count elsewhere: a tie, so the soft top is kept
  (owner rule: fewer quads, soft top on a tie). The open screen's numbers
  stay in a comment next to the buggy's data.
- Before the shift of D-BUG-20 (CoM 0.60 m) the chase view was 24 for both;
  the lower CoM puts the chase camera higher over the tub, which shows two
  more faces.
- Saloons for comparison: 24 from behind, 33 all round. Getting there: the
  first shape (trapezoid fenders, 8-point tub, front fender tops above the
  hood) took 29 / 39 / 46; triangle fenders, a 6-point tub and the hidden
  faces above brought it down.
- Not measured: Saturn frame times with six buggies (the Sidewinder race).
  The static model data grew with VRX_CAR_MAX_PARTS 8 (estimated, not
  measured: about 12 KB more bss; the disc's bss is now 539264 bytes).
