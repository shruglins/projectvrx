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
