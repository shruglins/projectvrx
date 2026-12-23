# Decisions - night races (D-NGT-*)

Proposal: Claude Doc "Night races with headlights: proposal" (project
thread, 2026-12-22). Owner 2026-12-23 00:15: "implement it in both pc and
saturn following your proposals in the choices/questions you mention".

## D-NGT-1 - What a night race is (2026-12-23 00:18) - by: claude

- Asphalt circuits only (test circuit, Maple Valley, Trial Mountain), arcade
  single races only; the career and the off-road circuits stay by day.
- Looks only: physics, opponents, laps and hashes are the day's.
- The player's car and the two nearest ones light the road. A car that is no
  longer among the nearest fades out in 16 ticks before its place goes to the
  next, so no light jumps. The others only show their lights.
- Dark = (0.20, 0.23, 0.36) of the day colour, a beam adds up to (1.45, 1.36,
  1.0): the unlit road just shows. Beam: 36 m long, 1.3 m + 0.3 m per metre
  to each side, soft edge, fades with height, follows the car's pitch.
- Whole-circuit cameras: an even, brighter night (a third of full light), no beams.
- Rationale: the proposal's defaults, which the owner took.

## D-NGT-2 - One light, two renderers (2026-12-23 00:18) - by: claude

- engine/graphics/vrx_night.[ch], fixed point, shared: chooses the lights and
  holds the beam table. The Saturn asks for the light at quad corners, the PC
  at every pixel (vrx_night_pixels.[ch], float) with the distance taken from
  the triangle's plane, small3dlib's depth not being perspective correct.
- The PC's distances take 0.6 MB: the render memory alarm in test_debug.c
  goes from 3 to 4 MB. Day pictures do not change.

## D-NGT-3 - Saturn: Gouraud shading (2026-12-23 00:18) - by: claude

- vrx_quad has four light levels of 4 bits. Quads with one level are drawn
  flat, the others with a VDP1 Gouraud table; the tables follow the end mark
  in the command list, so one transfer brings both.
- One warm light colour, so a table entry is [colour word][level]. Half
  transparency was not used: about six times slower on VDP1.
- Road pieces near a light are cut into 4 strips with grass beside them out
  to the barrier (the VDP2 ground has one colour); road marks that go from
  light to dark are cut in 4. Barriers and trees beyond 80 m are skipped.

## D-NGT-4 - Lamps and stars (2026-12-23 00:18) - by: claude

- Test circuit: 4 lamps on the start straight, alternating sides. Maple
  Valley: 2 at ground level, either side of its bridge. Trial Mountain: none.
  Posts stand behind the barrier, so nothing can hit them.
- 96 stars, the same on both. They turn with the camera.

## D-NGT-5 - Picking it (2026-12-23 00:18) - by: claude

- SELECT TIME (DAY / NIGHT) after an asphalt circuit; it opens on the last
  choice. "Race again" and the replay keep it. PC without menus: --night.
  Saturn runner: 7,C,M,S,1 (circuit, camera, seconds, night).

## D-NGT-6 - Saturn: night drawing made cheaper (2026-12-23 09:41) - by: claude

- First disc, Maple Valley 7,3,0,15,1 in Ymir: 48.4 ms a picture (road 21.3,
  objects 23.5), 259 of 311 late. Counted SH instructions in the cloud (the
  Saturn's drawing code, first 15 s): 1.19 M a picture, 0.81 M by day.
- Day and night: stretches of 16 segments outside the picture are skipped
  whole, road and barriers (vrx_road_quads_seen). Day pictures are the same
  quads on all six circuits (one quad beyond the edge of the picture more).
- Night: only lights that reach a thing are looked at (vrx_night_reach); a
  car takes its light at four points and never from its own headlights; light
  in 32-bit sums; road pieces of two segments at least, two strips instead of
  four from 22 m on; grass only where light falls; road up to 160 m; marks
  that cross light and dark in 3 pieces; no patches, no skid marks in the
  dark; no wheels on cars beyond 24 m (12 m unlit).
- Now 0.68 M instructions by night, 0.67 M by day. Leaving the patches out
  also cured a beam that went missing under a patch as wide as the road.
- To be timed on the Saturn again.

## D-NGT-7 - Combined with rain, the sky picture and brake lights (2026-12-23 10:28) - by: claude

- Local main de7ac3a merged into the branch. Night races are dry: NIGHT starts
  the race, DAY goes on to the weather, and back from the weather goes to the
  time screen on asphalt. The weather picked for day races is kept.
- The Saturn's sky picture is hidden at night (its own sky colour and stars).
  Brake lights glow at night like tail lights. LAMP, STAR and NIGHT_SKY stay
  the last palette colours. The back screen is written again at every start.
- Saturn runner: 7,C,M,S,N,W - night is number 4, the weather moved to 5.
- Checked on the owner's PC: PC build, ctest, 8 s launch at night (Maple
  Valley); Saturn disc 994,580 of 1,032,192 bytes, 37,612 free.
- Ymir, Maple Valley, first 15 s, six cars, same result as the PC both times:
  night 26.9 ms a picture, at most 33.8, 0 late of 451 (first version: 48.4,
  259 of 311 late); day 22.8 ms, at most 31.0, 0 late of 451.
- Not checked: the test circuit and Trial Mountain at night on the Saturn, the
  menus and a night replay on screen, brake lights at night on screen, a real
  Saturn.
