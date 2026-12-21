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

Owner, 2026-12-22 00:09, after listening: "both engine sounds should be
lower-pitched, and also the opponents. other effects are ok as placeholder,
but we will revisit them later. Implement them, specially interested in
Saturn, run minimal tests since you can't listen".

## D-SND-5 - Lower engines (2026-12-22 00:18) - by: claude

- The game's rpm becomes a "sound rpm" first: rpm * 146 / 256 + 250 (800 ->
  706, 3600 -> 2303, 6500 -> 3957). That is 2 semitones lower at idle, 8 at
  3600 rpm and 9 at the limiter. The pipe resonances are about 27 % lower.
- The line is in gen_sfx.py and vrx_sound.c. base_rpm in the manifest is a
  sound rpm. Loops now at 760, 1450, 2400, 3500; opponents at 2400.

## D-SND-6 - Shared logic, thin backends (2026-12-22 00:18) - by: claude

- engine/audio/vrx_sound.c reads the race once per picture and writes 14
  voices (sample, level, pan, speed). It never writes the race: the race
  hash is the same with sound (test suite 22).
- The samples are linked into both programs (.incbin). The PC plays the
  Saturn samples too, through vrx_sound_mix.c with the SCSP's pitch steps,
  so the PC is a preview of the disc. The 16-bit PC WAVs are not used yet.
- Hits are found by a jump in ground speed, not the contact flags, which
  would miss ticks between two pictures.

## D-SND-7 - Which car sounds like what (2026-12-22 00:18) - by: claude

- There is no buggy model. Autobahn 3 and Henry F have the saloon engine,
  the Bird Roadster the buggy engine, as player and as opponents.
- Opponents have no simulated engine: the player's gearbox at their speed.

## D-SND-8 - Saturn: the SH-2 writes the SCSP (2026-12-22 00:18) - by: claude

- platforms/saturn/sat_sound.c: SNDOFF keeps the 68000 stopped, the first
  SH-2 copies the samples to sound RAM at boot and writes the slot
  registers, 14 of 32 slots. So the missing 68000 compiler does not matter.
- One-shots loop on their silent last samples instead of ending, so no
  slot stops by itself and a later key-on cannot start it again.
- Called before the drawing, when no transfer to the VDPs runs.
