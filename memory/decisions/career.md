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
