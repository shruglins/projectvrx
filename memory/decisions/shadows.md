# Decisions - blob shadows (owner task 2026-12-23)

Branch blob-shadows, from main 2126889. Owner's item 9; PC only for now.

## D-SHD-1 - A dark patch on the ground under cars and trees (2026-12-23 16:11) - by: claude

- engine/graphics/vrx_shadow.c (portable, fx32, no state) says where a car's
  shadow lies: on the ground under it (vrx_track_ground_at with the car's own
  segment, so its own road at a bridge or level crossing), along its heading,
  a little larger than the body. 4 m up it is half as large and a quarter as
  dark. Strength 0.55 by day, 0.35 in rain, 0.25 at night.
- The PC does not draw a polygon. The pixels of the ground, road, marks and
  scenery that lie inside the shadow are darkened by where they are in the
  world (vrx_render.c, vrx_render_set_shadows): nothing to fight over depth,
  soft edges, and never on a car. Night light comes after it.
- Trees: a flat octagon just above the ground plane in the scenery mesh. Banks
  higher than the ground hide it. No shadows under other scenery.
- Without vrx_render_set_shadows the picture is what it was (tests, menu).
- The Saturn does not build vrx_shadow.c yet. For it: vrx_shadow_corners gives
  an octagon as three quads (or one quad), between the road and the cars.

## D-SHD-2 - What it would cost on the Saturn: an ESTIMATE, not measured - by: claude

- Three quads a car, 18 for six cars; one quad a car, 6. At about 61 us a quad
  (saturn_drawing.md, before D-SFD-1) that is at most 1.1 ms or 0.4 ms of CPU
  a picture; less since. The first CPU had 23.8 ms on average and 28.7 worst
  of 33 (Maple Valley at night, D-SFD-5), so one quad a car should fit.
- A search for the ground is extra per car: small on flat circuits (none).
- VDP1: half transparency reads the framebuffer and is several times slower a
  pixel; mesh is not. Mesh is the safer first try, also at night and in
  high-res. Trees: leave them out there.
- Memory: code and six vrx_shadow (40 bytes each); about 16 KB are free.

## D-SHD-3 - Smaller car shadows, the medium of four sizes (2026-12-24 14:02) - by: claude

- Owner: the shadow was too large; picked "Medium" from four sizes in the car
  viewer (tools/car_viewer, "Shadow size"). Beyond the wheels: side 40 -> 24 cm,
  ends 110 -> 92 cm (buggy 65 -> 55). A saloon's shadow is 2.18 x 4.99 m, was
  2.50 x 5.35 m. Both the PC and the Saturn (vrx_shadow.c); strength, shape and
  the smaller shadow in a jump as before. Tree shadows unchanged.
