# Decisions - car models and flat shading (owner task 2026-12-20)

Not an S5 slice: an owner task beside S5 ("3 different car models and some
flat shaded light in the polygons; important for the Saturn, the PC can stay
as it is if it needs a lot of changes"). Branch car-models-flat-shading.

## D-CAR-1 - Three models, looks only (2026-12-20 16:15) - by: claude

- BMW 323Ci (E46 coupe), Ford Focus 1.8i Zetec (Mk1 5-door), Mazda Eunos
  Roadster NA '93. Sizes from the owner's Gran Turismo wiki pages (read
  2026-12-20): 4488x1757x1369, 4152x1702x1430, 3955x1675x1235 mm.
- Visual only: one physics car for all three. The wheels stay at the
  physics mounts (wheelbase 2.55 m), the overhangs are the real ones, so the
  drawn lengths are 4.31 / 4.09 / 4.24 m. Race hashes unchanged (af11e9c7,
  ab1c62d3).
- Model 0 (BMW) is the default: a zero-filled scene draws it. The scene
  carries car_model and flat_shading; vrx_scene_set_car/set_body never
  touch them.
- Selection: Saturn pad Y, PC key M or "bmw" / "focus" / "mx5" / --car=N.
  Opponents take the other models in turn. Changing model does not restart
  the race. No menu (menus wait for D-S5-9/12).

## D-CAR-2 - Shape: convex parts split by planes (2026-12-20 16:15) - by: claude

- engine/graphics/vrx_car_models.c, shared by the Saturn quads and the PC
  renderer. Each part is a side profile pushed out sideways (half width may
  change with height: cabin tumblehome).
- Parts: lower body |x| < 0.65 m (inside the wheels) up to y = 0.17 m (the
  fender line, above the wheel tops at the static suspension length);
  upper body full width (0.84-0.86 m) from 0.17 m to the belt; above the
  belt a cabin (BMW, Focus) or a windshield and a roll bar split by
  z = -0.20 m (MX-5). Decals (lights, grille, cockpit) 2 cm out of a face.
- VDP1 has no depth buffer: faces of one convex part never overlap, and
  the planes y = fender, y = belt, x = +-0.65 m and z = 0 / split give the
  order with no sorting. Test "cars: models are convex and split" checks
  every assumption against the data.
- Budget: only the outer wheel caps (the inner ones face the lower body,
  1 cm away). Measured in the container: 24 quads from the chase camera
  (the old box car took 24-25), at most 33 from any side. Saturn frame
  times are not measured yet.

## D-CAR-3 - Flat shading (2026-12-20 16:15) - by: claude

- One light, from above, behind and left of a car driving along +Z
  (vrx_light_dir). Shade level 0..7 per polygon from its normal (0 lit,
  7 facing away = 116/256 of the colour); each level 20/256 darker.
- Colour word = vrx_color | level << 8 (vrx_palette.h); level 0 is the old
  palette colour, so everything unshaded is unchanged. The Saturn builds a
  VDP1 colour table of all entries x 8 levels once (464 bytes).
- Cars only (bodies and tyres). Road, barriers, trees and gantry keep their
  flat colours.
- PC: same shading per triangle when scene.flat_shading is set (the game
  sets it, the tests do not, so the colour tests stay exact). Faces looking
  down are left out of the PC mesh: small3dlib's depth is not perspective
  correct and they showed through the deck.

## D-CAR-4 - Older tests adapted to the new shapes (2026-12-20 16:15) - by: claude

- render yaw sign: by the cabin (glass) instead of the old raised nose box.
- render steering: seen from the left side; from behind the body now
  covers the front wheels.
- race opponents drawn: > 100 body pixels (was 200); the far car shows
  glass and lights too (measured 192).
- quads picture matches the PC: cars 12 m off centre (was 13); the longer
  models stuck through the barrier there, which no drawing order shows.
  Worst picture now 85 wrong pixels (was 208).

## D-CAR-5 - Checked on the owner's PC (2026-12-20 17:15) - by: claude

- Saturn build failed in vrx_road_quads.c (-Wbad-function-cast) on S5-8
  code (14bb6a8), so main has the same fault. Fixed in cars-3 (26874f0).
- The three models were built on first use, inside the first picture:
  objects 18.4 ms, whole picture 32.9 ms, close to the 33.3 ms limit. Now
  built in game_init (sat_game.c).
- Ymir 0.4.3, one driven lap, one car, avg / max ms:

| | main + build fix | this branch |
|---|---|---|
| Objects | 6.7 / 8.7 | 7.2 / 9.2 |
| Whole picture | 17.7 / 21.9 | 18.2 / 22.4 |
| Quads max | 246 | 244 |

- Load test, six fully simulated cars: 387 quads max, objects 15.3 / 17.4
  ms, 372 of 373 pictures late (physics about 99 ms per picture). This is
  not the game's race, whose opponents use the light model. No baseline
  of main was taken for it.

## D-CAR-6 - Accepted and merged to main (2026-12-20 17:20) - by: owner

- Owner: "flat shaded looks good, please merge it to main", and the three
  car models with it. Fast-forward fa1b8b7 -> eb1dda2. Build and tests green
  on main (Windows, af11e9c7 / ab1c62d3), Saturn disc builds.

## D-CAR-7 - Menu cars through a narrower view (2026-12-21 00:20) - by: claude

- Owner (2026-12-21, Saturn menu picture): the lower part of the three
  cars looks stretched against the upper part. The models are not the
  cause (sizes as in D-CAR-1). The menu camera used the game's 90 degree
  view and stood about 8-9 m from the car, so the end nearest the camera
  (the lower part of the picture) came out much bigger than the far end.
- Fix: vrx_render_scene.camera_zoom (focal length times N; 0/1 = normal).
  The menu sets 3 and puts the camera 3x farther, so the car keeps its
  size in the square. PC: small3dlib focal length times N. Saturn: the
  car's view-space depth divided by N once per car in car_quads (no cost
  per vertex; a first try with a variable focal length in vrx_quads.c
  cost 0.1 ms a picture in the race and was dropped). PC main.c sets
  camera_zoom = 0 for the race scene (stack variable).
- Race untouched: Saturn runner 3 and 4, before (main) -> after: race
  873d4c00 / b59f2d76 same as the PC; all avg 18.94 -> 18.94 ms, max
  23.26 -> 23.26; figure 8 27.22 -> 27.22, max 33.96 -> 33.95; quads max
  357 / 539 both. Menu 6,1,1,0: CPU avg 6.2 ms, max 18.2, quads max 111.
- The race chase camera has the same 90 degree effect on the player's own
  car; not changed (whole game look, Saturn polygon load). Owner's call.
- 2026-12-21 00:23, owner: "what you did is incorrect". D-CAR-7 is NOT
  what the owner meant; do not merge it. Next: the owner shows the problem
  with pins in the car model viewer (artifact "VRX car model viewer",
  https://claude.ai/artifact/RWdPVhpUtpVbM1yvj96Eda, source
  tools/car_viewer/index.html: the model data of vrx_car_models.c redrawn
  in three.js, pins with notes, profile editor that copies C, OBJ copy for
  Blender).

## D-CAR-8 - The owner's car shapes (2026-12-21 00:52) - by: claude

- Owner (2026-12-21 00:34, numbers from the car model viewer): lower and
  upper body half width 0.80 m on all three cars (was lower 0.64, upper
  0.84-0.86); the Autobahn 3's lower body as long as its upper body (z
  193 to -238). Nothing else changed. D-CAR-7 code undone.
- VRX_CAR_LOWER_HALF_WIDTH 0.65 -> 0.80. The wheels (0.65-0.85 m out) now
  stand 5 cm out of the body. Saturn: the wheels on the camera's side,
  drawn after the lower body, get their inner face at the body side, so
  only the outer 5 cm is drawn (a corner may dip in when steered). A
  corner-by-corner cut cost 0.46 ms a picture; this costs 0.05 ms.
- Tests: wheel render tests (visible, suspension, spin) look from the
  left side (from behind only 5 cm of wheel shows); "fenders over wheels"
  became "upper body as wide as the lower body"; race quads hash
  re-pinned 0x865022ce -> 0xf20dac06. Quads per car unchanged: 24 from
  behind, 33 at most.
- Saturn (main cb11575 -> branch), runner 3: race 873d4c00 same as the
  PC, all avg 22.08 -> 22.12 ms, max 25.75 -> 25.80, quads max 398 both;
  runner 4: b59f2d76 same, 27.24 -> 27.29, max 33.98 -> 34.03, 539 both,
  0 late. Menu 6,1,1,0: CPU avg 6.07 ms, quads max 106 both.
- The car model viewer (tools/car_viewer, artifact) now holds these
  numbers.
- 2026-12-21 00:53, owner: "merge to main". main fast-forwarded cb11575 ->
  a5b8e19 (local; not pushed, the owner asked for the merge only).

## D-CAR-9 - Finer Autobahn 3, a trial (2026-12-23 23:35) - by: owner (what), claude (how)

- Owner: try the polygons the headroom estimate found (about 25 more visible
  per saloon, 75 to 80 in the body), flat shading kept. Autobahn 3 first; the
  other two saloons wait for the owner's verdict. Branch saloon-car-detail,
  NOT merged.
- 25 -> 80 body polygons: slanted bumper corners, shoulder crease, rounded
  roof, A/B/C pillars, black wheel arches, side strip, wrap-round lights,
  plates, air intake, rear skirt, door mirrors. Length, width and height as
  in D-CAR-8. Wheels unchanged.
- Quads drawn: 47 from the chase camera (was 24), at most 61 from any side.
- The body is a ready mesh (vrx_car_mesh.h) written by
  tools/gen_saloons.py from planes, so every part stays convex with flat
  faces and the drawing order needs no sorting. Side faces are cut into
  coloured pieces instead of decals: no overdraw. The mirrors are two more
  parts, outside the planes x = +-75 cm (mirror_part).
- Corners and faces of all models now sit in two shared pools instead of
  fixed arrays per part.
- PC only: the upper body reaches 1 cm down over the lower one, or single
  pixels stay open along the cut sides.
- Race quads hash re-pinned 0x45738b9a -> 0xb43d5fa3.
- tools/car_viewer shows it before and after, side by side; the new mesh has
  no number fields (paste gen_saloons.py --json into MESHES after
  a change).
- Checks: see CURRENT_STATE. Saturn frame times not measured.

## D-CAR-10 - Finer Henry F and Bird Roadster (2026-12-23 23:55) - by: owner (what), claude (how)

- Owner on D-CAR-9: "i like it, go". Same treatment for the other two; same
  branch saloon-car-detail, NOT merged.
- Body polygons: Henry F 25 -> 77, Bird Roadster 29 -> 75. Drawn from the
  chase camera / at most: Autobahn 3 47 / 61, Henry F 40 / 58, Bird Roadster
  49 / 59 (were 23-24 / 31-33). Sizes as in D-CAR-8.
- Bird Roadster: the windscreen has pillars, the cockpit two seats (glass
  colour), door handles.
- The generator is tools/gen_saloons.py now, all three cars in
  engine/graphics/vrx_car_mesh_saloons.c.
- Saturn: CAR_QUADS 400 -> 520, or a split screen half could run out (four
  cars, 256 with shadows).
- Race quads hash re-pinned to 0xa1d89dc6. Figure 8 lists up to 747 quads,
  asphalt circuits up to 944 (test drive on the PC).
- Not measured: Saturn frame times. All six cars of a race are now finer.
- Merged into local main 2026-12-23 23:53 by merge commit 4b94596 (owner: "merge it to main").
  PC build + ctest + launch green on the owner's PC, Saturn build 93,288 bytes
  of high work RAM free, disc not run.
