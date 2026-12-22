# Decisions - career mode (owner task 2026-12-22)

Branch career-mode, from local main c3c7434.

## D-CRR-1 - Rules and first balance (2026-12-22 22:11) - by: owner (rules), claude (numbers)

- Owner: choose off-road or asphalt circuits; 3 years, every circuit twice
  a year; points by final position; points buy max speed, acceleration or
  tyre grip, 5 tiers each; opponents upgrade too; optional car damage from
  hitting cars and barriers (max speed and acceleration fall), repaired
  completely for points after a race. "choose an initial balance for all of
  this and later on we can tweak them."
- 3 circuits a category, 6 races a year, 18 in all, 3 laps each, player
  from the last grid place. Asphalt: test circuit, Maple Valley, Trial
  Mountain with the saloons. Off-road: figure 8, Sidewinder, Big Dukes with
  the buggy, rivals in buggies on the figure 8 too.
- All balance numbers are at the top of engine/career/vrx_career.c: place
  points 10 8 6 4 3 2; tier prices 3 5 7 9 12 (108 for everything; 18 wins
  are 180); repair 1 point per started 20 % (5 at most); rivals have 8, 10,
  12, 13 and 15 of 15 tiers after the last race, bought evenly.
- Claude's reading, not the owner's words: a table a year (the rivals score
  too, ties to the player) and a champion each year; giving up counts as
  last place; no restart; one career saved, a new one replaces it; closing
  the game during a race does not count that race.

## D-CRR-2 - Upgrades in the physics - by: claude

- vrx_car_tune: per tier +2.5 % top speed, +4 % acceleration, +3 % grip.
  Torque is multiplied by a, drag by a/s^2, so acceleration leaves the top
  speed alone; grip multiplies mu. Zero = as built, bit for bit: every pin
  holds. The race hash does not include tunes.
- Opponents (light model): corner speed by about sqrt(1 + grip), top speed,
  acceleration, steering and brake grip. Lone rival's best lap (s) with all
  areas at 0 / 2 / 5: test 23.37 22.60 21.58; figure 8 35.27 34.20 32.77;
  Sidewinder 42.08 42.38 38.85; Maple 62.18 60.20 57.52; Trial 61.62 59.62
  56.88; Big Dukes 40.45 39.20 37.93. Grip gives them most; Sidewinder does
  not fall steadily (jump landings, probably).

## D-CRR-3 - Car damage - by: claude

- The player's only. From the change of velocity in a hit beyond 0.5 m/s:
  0.9 % per m/s at a barrier, 2 % per m/s against a car. Full damage: -30 %
  acceleration, -20 % top speed; it works at once and stays until repaired.
- Shown on the race panel only with the option on.
- A crude scripted driver took 8-15 % in three laps on asphalt, 53-100 % on
  Big Dukes: may need softening off-road after the owner's drives.

## D-CRR-4 - Screens and flow - by: claude

- vrx_menu_career.c (shared by both machines). CAREER needs
  vrx_menu_set_career, so runner scripts keep it grey as before.
- In a career race the restart, next car, next circuit (and the Saturn's
  determinism check) are off. PC: Enter after the finish, Backspace twice
  within 3 s to give up. Saturn: START, L held + START.

## D-CRR-5 - The save - by: claude

- 64 bytes, version and checksum, the same on both machines. PC:
  %APPDATA%\ProjectVRX\career.sav (written to a temporary file first).
  Saturn: internal backup RAM through the BIOS library, VRXCAREER01, never
  formats, off under the test runner.

## D-CRR-6 - Built and checked on the owner's PC (2026-12-22 22:20) - by: claude

- PC (0867f11, Debug): build clean, ctest passes (80 s), 8 s launch in the
  menus fine. A fresh build folder also needs
  -DCMAKE_RC_COMPILER=C:/Users/admin/tools/vrx-toolchain/windres.bat.
- Saturn: sat_save.c did not compile. YAUL has its own backup API (bup.h)
  and its names clashed. Now the save uses that API (crr-4). The vectors,
  layout and return codes written from memory agreed with it; three things
  changed: a full backup RAM no longer stops an old save from being read or
  replaced; the directory layout is checked at compile time; pad requests
  (INTBACK, from the blank interrupt) stop while saving, because YAUL sends
  SMPC commands around each backup call and the two can lock up.
- Size: text 298,383, data 160, bss 590,848 = 889,391 of 1,032,192 bytes,
  142,801 free (main 8a9ee4a: 193,184).
- Save, in Ymir with the BIOS library, by a temporary test disc (not
  committed): 30 of 30 store + load rounds good, the file is listed
  (VRXCAREER01, 64 bytes, 2 blocks) and loads after a second boot.
- Menu in Ymir: runner 6,0,0,0 fine (CAREER grey there on purpose); started
  without the runner, CAREER can be picked and the backup RAM is untouched.
- Not checked: the career screens and a career race on the Saturn, saving
  from the real game flow, a full backup RAM, a real console; on the PC a
  career played with the keyboard.

## D-CRR-7 - Owner's feedback on the career, six points (2026-12-22 23:43) - by: claude

- Owner, 2026-12-22 22:12: on to the result by START or after 5 s; replays
  with 3-4 kinds of Formula 1 style cameras; a button to look back; reverse
  by holding the brake at a standstill; brakes as a fourth upgrade; music in
  the race. D-CRR-8..13, branch career-feedback on career-mode c739b74.

## D-CRR-8 - Reverse gear - by: claude

- Brake held 18 ticks at a standstill selects reverse, up to 8 m/s; the
  throttle ends it. Replaces "no reverse gear" (D-S2d-6). The games switch it
  on after each start (vrx_race_set_reverse); scripted runs do not, so every
  pinned hash holds. The HUD shows R.

## D-CRR-9 - Brakes upgrade - by: claude

- Fourth upgrade, five levels, 4 % more braking each: 25 m/s to 0 in 35.9 m
  at level 0, 31.1 m at level 5 on asphalt. Opponents get it too and brake
  later. A full set now costs 144 points, so the rivals' 20-step upgrade
  schedule was stretched. Save version 2 reads version 1 (brakes 0).

## D-CRR-10 - On to the result by itself - by: claude

- START / Enter, or 300 ticks after the player's finish. An arcade race goes
  to a new RACE OVER screen (race again, watch replay, main menu). On the PC
  with --no-menu the race just goes on as before.

## D-CRR-11 - Look back - by: claude

- While held: PC B, Saturn R, Z or X. Next circuit moved to L+Y and the stage
  times to L+X; next camera (L alone) and L+R/Z are as they were.

## D-CRR-12 - Music in the race - by: claude

- add-race-songs merged (D-MUS-1); nothing had played the songs until now.
  They take turns by race, start over at the end, stop in the menus; a replay
  has its race's song, a restart does not restart it.
- PC: decoded by Windows (Media Foundation, pc_song.c), no new library, from
  music/ beside vrx.exe, in the background. Windows N without the media pack
  runs without music.
- Saturn: CD audio tracks 2 and 3, made at build time, not committed (38 MB).
  The drive is free: SOUND.BIN is read once at boot.
- Both at half level: rms 2,200 against 2,000 for the effects in a six-car
  start; no clipping in the 20 s measured (one song at a time, PC mixer).

## D-CRR-13 - Replay - by: claude

- vrx_replay: the whole vrx_race as it stood on the grid plus the player's
  input, run-length packed (8,192 runs, 16 KB); playing steps the race again.
  A full buffer ends the replay there. A replay never counts for the career.
- vrx_tv_camera: about one camera per 110 m, 4 to 8 on today's circuits,
  taking turns: pan, long lens, low at the barrier, crane. Placed from the
  track data outside every barrier, clear of trees, where they see most of
  their stretch (90-100 % of the samples per circuit). A bridge can still
  hide the car for a moment (Maple Valley's crane).
- Scenes have a zoom; without one all pictures are as before. Zoomed PC
  pictures drop what lies outside, or small3dlib's coordinates overflow.
- Checked: tests/test_replay.c (arcade; career with upgrades and damage; same
  bytes twice). Saturn runner 8,3,12: race and replay 08209912, 28 late
  pictures in the 15 s replay.
- Built 2026-12-22 23:43: PC build, all 247 tests, 8 s launches; Saturn 923,138 of
  1,032,192 bytes, 109,054 free; menu boots; the drive reports track 2 playing
  in Ymir. Not checked: anybody listening, the new screens and buttons by
  hand, the career flow on the Saturn, a real console.

## D-CRR-14 - Merged into local main (2026-12-22 23:54) - by: claude

- Owner: "it's great, merge to main". Fast-forward c3c7434 -> 0fd92a3
  (career-mode, add-race-songs, career-feedback); no conflicts, no build or
  tests on the merge (D-HUD-2). main not pushed.
