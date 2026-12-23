# Decisions - rain (owner task 2026-12-22)

## D-RAIN-1 - What was agreed (2026-12-23 00:19) - by: claude

- Owner: rain on the tracks; no spray; random in the career, selectable in
  arcade; then "implement it with the proposals you mention".
- Three weathers: dry, rain, heavy rain, one for the whole race. Dry is the
  game as it was, bit for bit (every pinned hash unchanged).
- One layer of falling streaks on the VDP2. Two layers only if one looks
  flat. No VDP1 streaks, splashes, spray or fog.

## D-RAIN-2 - Wet grip (2026-12-23 02:47) - by: claude

- engine/world/vrx_weather.c: a table per weather. Asphalt 0.70 / 0.58
  (dry 1.00), grass 0.30 / 0.25, gravel 0.50 / 0.45, kerbs 0.50 / 0.42,
  dirt 0.55 / 0.47, mud 0.38 / 0.32. Laps about 16 % slower in rain.
- The segments take their grip when the circuit is generated, so the weather
  is set before vrx_circuit_load. The racing lines are built from the
  segments: opponents plan wet corners and braking by themselves.

## D-RAIN-3 - Opponents' brakes (2026-12-23 02:47) - by: claude

- They brake at a fixed 7 m/s^2, more than wet tyres hold. In rain at most
  9 m/s^2 times the grip under the car (6.3 on wet asphalt), also for the
  distance they keep to the car ahead. Not used in the dry.

## D-RAIN-4 - Colours (2026-12-23 02:47) - by: claude

- vrx_palette_rgb: 18 colours have a wet version (road darker and bluer,
  ground, marks, grey sky). The table vrx_palette stays the dry one.
- Grey light: vrx_rain_light, subtracted from the whole picture but not from
  the HUD. On the Saturn the VDP2's colour offset A.
- The sky picture (D-SKY-1) becomes a closed grey sky by its 256 colours
  alone (sat_sky_colors): the clouds stay, with little contrast.

## D-RAIN-5 - The falling rain (2026-12-23 02:47) - by: claude

- engine/graphics/vrx_rain.c, shared: 96 streaks on a sheet of 256x128 that
  scrolls down 13 to 19 pixels a tick, faster at speed. The streaks are in 15
  groups; 6 (rain) or 11 (heavy) of them shine in a picture, others in the
  next. They lean against the camera's turn, two steps each way.
- Saturn, sat_rain.c: NBG2, priority 7 under NBG0 (the HUD wins a tie), 16
  colours, 16x16 characters. Three tile sets (lean 0, 1, 2; mirrored for the
  other side) and five pages in the upper half of bank 0, 0x10000-0x1E7FF.
  Reads T1 and T2 of bank 0. Colours 16-31.
- Added to the picture (CCCTL 0x0104), not mixed by a ratio: black then adds
  nothing, so a group is switched off by its colour alone, and brightness is
  per group. A ratio would show the dark streaks.
- The colour offset follows the topmost layer of a pixel, so NBG2 has it too.
- The PC draws the same sheet into its picture before the HUD.

## D-RAIN-6 - Choosing the weather (2026-12-23 02:47) - by: claude

- Arcade: a screen after the circuit, DRY / RAIN / HEAVY RAIN; the last
  choice is kept, "race again" keeps it. PC arguments "rain" and "heavy".
- Career: 70 % dry, 20 % rain, 10 % heavy, drawn from a number saved with the
  career and the race number, so loading again changes nothing. Shown under
  the circuit on the career screen. The number comes from the moments the
  menu buttons were pressed. Save version 3; older saves load and use their
  checksum as the number.
- A replay keeps the weather of its race.

## D-RAIN-7 - Sound (2026-12-23 02:47) - by: claude

- One loop, 0.78 s, 17,204 bytes, last in the bank so nothing else moved;
  its own voice, number 13 (16 and up are the CD's). 5 dB softer in rain than
  in heavy rain. Pure synthesis like the others; nobody has listened yet.

## D-RAIN-8 - What was checked (2026-12-23 10:16) - by: claude

- Linux container: 256 tests, 0 failures, dry hashes unchanged; PC pictures
  of the three weathers and both menu screens looked at. The Saturn tiles were
  decoded from a copy of video RAM and are the streaks of the sheet.
- Owner's PC, no code fixes needed: PC build without warnings, 258 tests with
  0 failures, 8 s launch (maple rain); Saturn build, 95,908 bytes free.
- Ymir, Maple Valley, 12 s with six cars: 4 / 4 / 5 late pictures of 359 in
  dry / rain / heavy rain. The rain falls over the race and behind the HUD,
  the road is darker, the sky grey; dry looks as before.
- Not checked: flicker (still pictures only), the lean and the rain at speed
  (at most about 40 km/h seen), the sound, the weather menu, career and
  replay on screen, the other circuits, a real Saturn.
- Runner: weather as the last number of commands 7 and 8.
- Known: it also rains inside the short tunnel of the off-road figure 8.

## D-RAIN-9 - Merged into local main (2026-12-23 10:18) - by: claude

- Owner: "merge". rain-weather into local main by fast-forward from f36d662;
  main not pushed. No build or tests on the merge (D-HUD-2).
