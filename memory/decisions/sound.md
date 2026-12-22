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
  flat four, short pipes).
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
- The samples are linked into the PC program (.incbin); the Saturn reads
  them from a file on the disc (corrected 2026-12-22 00:37, D-SND-9: linked
  in, the program was 82 KB over the 1 MB of work RAM). The PC plays the
  Saturn samples too, through vrx_sound_mix.c with the SCSP's pitch steps,
  so the PC is a preview of the disc. The 16-bit PC WAVs are not used yet.
- Hits are found by a jump in ground speed, not the contact flags, which
  would miss ticks between two pictures.

## D-SND-7 - Which car sounds like what (2026-12-22 00:18) - by: claude

- The buggy has the buggy engine, the three saloons share the other, by the
  car number of each body (local main ab8d39c, the buggy, was merged into this
  branch for it).
- Opponents have no simulated engine: their car's gearbox at their speed.

## D-SND-8 - Saturn: the SH-2 writes the SCSP (2026-12-22 00:18) - by: claude

- platforms/saturn/sat_sound.c: SNDOFF keeps the 68000 stopped, the first
  SH-2 loads the samples from the disc to sound RAM at boot (corrected
  2026-12-22 00:37, D-SND-9) and writes the slot registers, 14 of 32 slots.
  So the missing 68000 compiler does not matter.
- One-shots loop on their silent last samples instead of ending, so no
  slot stops by itself and a later key-on cannot start it again.
- Called before the drawing, when no transfer to the VDPs runs.

## D-SND-9 - Saturn samples from the disc (2026-12-22 00:37) - by: claude

- Why: linked in, the program needed 1,114,272 of 1,032,192 bytes (82,080
  over). The samples are only needed once, at boot.
- platforms/saturn/Makefile builds SOUND.BIN from vrx_sound_data.c (same list
  as the PC) and fails if its size is not VRX_SOUND_BANK_BYTES.
- platforms/saturn/sat_cd.c reads it through one 2 KB buffer. Not YAUL's
  cdfs / cd_block_sector_read: they wait for the drive without a limit or
  stop on an assert. Here every wait ends; 3 tries, 15 s in all, then the
  volume stays 0 and the game runs silent.
- Fixed on the way: the runner commands skip the menus, where the sound state
  was set up, so vrx_sound_scsp_pitch(0) looped for ever (sound_ready).
- Measured (Ymir, muted): text 266,468, data 156, bss 542,432, 223,136 bytes
  free. 311,088 bytes loaded in 1117 ms, 1 try, 0 bad words, checksum of
  sound RAM after the race = SOUND.BIN (0ced5265). Runner command 3: same as
  the PC, 0 late, sound 167 us a picture (170 at most), picture 22.7 ms avg,
  27.7 worst. Slots 0-6 envelope at full; slots 2 and 3 past sample 4096.
- A disc without SOUND.BIN: gives up in 218 ms, race same as the PC.
- Not checked: how it sounds; a real Saturn (drive spin-up and seek times);
  the menus and the other circuits with sound.

## D-SND-10 - Merged into local main (2026-12-22 21:50) - by: claude

- Owner: "merge". Merge commit 1913c9f, not pushed, no build or tests on the merge (D-HUD-2); effects other than the engines are placeholders to revisit.
