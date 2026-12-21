# Decisions - sound effects (owner task 2026-12-21)

Owner, 2026-12-21, on a proposed list: "create all of them except for the
nice to have list (from that list only add the opponent engines with doppler
effect), create the effects thinking on saturn capabilities". Branch
saturn-sound-effects from main 6ca3d20. Not merged. Files only: no game code.

## D-SND-1 - Synthesised, from one script (2026-12-22 00:04) - by: claude

- tools/gen_sfx.py makes all 35 effects from maths (numpy, scipy). No
  recordings, so no licence or credit. Same output on every run.
- Loops are filtered on a circle, so the end runs into the start.

## D-SND-2 - Format (2026-12-22 00:04) - by: claude

- PC: mono 44.1 kHz 16-bit WAV. Saturn: mono signed 8-bit at 22050 Hz, or
  11025 Hz for dull sounds, plus 4 guard samples. 8-bit halves the memory;
  the quantisation noise measured 38 dB or more below each sound.
- 302.5 KB of the 512 KB for everything, 209.5 KB left. Music is expected
  as CD audio, which takes no sound RAM.
- Register use follows MAME's SCSP source (LEA is the first sample not
  played). Nothing was played on a Saturn or in Ymir.

## D-SND-3 - Engines and opponents (2026-12-22 00:04) - by: claude

- Player: four loops (900, 2000, 3600, 5600 rpm) crossfaded, a limiter loop
  and a shift blip, for the saloon (even four) and the buggy (uneven
  flat four, short pipes). The game has no buggy model yet.
- Opponents: one 3 KB loop each, two nearest cars only, one slot per car.
  Doppler = pitch shift by closing speed / 128 (a bit shift, 2.7 times the
  real effect, which is too small to notice at race speeds).
- How the game should drive it: assets/sounds/README.md.

## D-SND-4 - Checks (2026-12-22 00:04) - by: claude

- tools/check_sfx.py: 35 sounds, 0 failures (format, length, clipping, DC,
  loop seams, 8-bit against PC, engine pitch against base_rpm).
- Not checked: how they sound. The agent cannot listen; the owner judges.
- No PC build, ctest or Saturn disc was run: no game code changed.
