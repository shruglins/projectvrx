# Decisions - race panel and start countdown on the Saturn (owner task 2026-12-21)

Owner, 2026-12-21: "in the pc version there is the position and laps in
the HUD top left, also the 3-2-1 UI before starting the race which do not
exist in Saturn. add them in Saturn". Branch saturn-race-hud, worktree
.worktrees/saturn-race-hud, from local main 3e0ea18. Not merged, not pushed.

## D-HUD-1 - Race panel and countdown on the Saturn (2026-12-21 11:39) - by: claude

- One source for both platforms: vrx_hud_race_get (vrx_hud_values.c/.h)
  gives place/cars, lap/laps (lap kept in 1..laps), and the middle text
  "3" "2" "1", "GO" (first second of racing), "FINISHED Pn". The PC's
  vrx_hud_draw_race now draws from it (same picture as before; ctest green).
- Saturn (sat_hud.c): two more bands of the NBG0 4-bit bitmap, besides the
  bottom panels. Top left, rows 9..36: panel 136 wide, POS and LAP labels,
  values at scale 2 (the PC's layout at half size). Middle: scale 6 (3 for
  FINISHED) in the PC's yellow (light blue finished) with a dark shadow,
  transparent around the letters, centred on the screen. At 2/5 of the
  height it sat on the yellow start gantry with the chase camera and could
  not be read, so it is centred, just under the gantry.
- The race panel is hidden while the stage times (pad X) are on, since they
  are text in the same corner, and in races without a grid (driven-laps
  and determinism checks). The middle text stays.
- Cost: only changed characters are drawn; rect/glyph now fill a word (4
  pixels) at a time and a glyph is drawn as runs of lit pixels. That made
  the whole HUD cheaper than before (avg 1.18 -> 0.89 ms) and the picture
  where GO appears costs about the old HUD worst (3.0 ms).
- Measured (runner, normal 352x240 disc; main 3e0ea18 in brackets):
  command 3 avg 21.8 (22.1) ms, worst 26.8 (25.8), 0 late, race same as
  the PC; command 4 avg 27.0 (27.3), worst 35.4 (34.1; over 33.3 on main
  already, D-S5-31), 0 late, same as the PC; command 1 and command 2 (HUD
  hash f69cfa82) same as the PC. PC: build + ctest 1/1 green.
- Disc for the owner: C:\Users\admin\tools\saturn-builds\race-hud\vrx.cue.

## D-HUD-2 - Merged and pushed; no extra tests on merge (2026-12-21 11:43) - by: claude

- Owner: "merge to main and push to github, do not do any extra tests when
  merging to main unless i ask for it". main fast-forwarded 3e0ea18 ->
  ac88691 and pushed (origin cb11575 -> ac88691, so the camera switch went
  up too). Standing rule: a merge to main runs no build or tests of its own
  unless the owner asks; the branch's own checks stand.

## D-HUD-3 - Arcade race HUD on the PC and the Saturn (2026-12-23 14:17) - by: owner (style), claude (how)

- Owner: "i want to improve the hud, make mockups for all the three elements",
  three styles, then picked "Arcade" of Arcade, Dials and TV timing. Branch
  arcade-hud. Mockups and their code: the project's shared folder,
  hud-proposals/.
- One drawing for both machines: `engine/graphics/vrx_hud_panel.c`, two bands
  of 4-bit pixels, 320 across. The PC shows them twice as large
  (`vrx_hud.c`), the Saturn copies what changed to NBG0 (`sat_hud.c`).
- Place with its ending, lap, damage top left; times top right; speed, gear
  and 18 rev bars bottom right. From the upshift speed on every lit bar and
  the gear are red. The exact RPM number is gone. Countdown, GO, FINISHED,
  the pause menu and the top line keep their places, in the new colours.
- Digits: strokes in `tools/gen_hud_digits.py`, 3,494 bytes of bit masks in
  `vrx_hud_digits.c`. They are made into 4-bit pictures with their edge once,
  at the first race, in low work RAM (24,000 bytes; the bands 18,560). No
  sprites, no more VRAM, 13 colours.
- The whole-circuit cameras are as before: the rev bars touch the road at the
  bottom right on Trial Mountain.
- A lap over 9:59.99 shows 9:59.99.
- Built on the owner's PC (2026-12-23 15:23, by: claude), main 297e7bd merged in, no
  code fixes: ctest 1/1, 8 s launch, clean Saturn build with 16,684 bytes of
  high work RAM free (23,820 with the options menu, D-OPT-2), 8 s race start
  on Trial Mountain in Ymir.
- Before the first crossing of the line the large time is 0:00.00: large
  dashes ran into the colon. LAST and BEST keep their dashes. (2026-12-23 15:28,
  by: claude; PC build, all 272 tests, 8 s launch, Saturn build with 16,588
  bytes of high work RAM free, race start in Ymir.)
- Merged into local main by fast-forward 297e7bd -> 36afce1 (2026-12-23 15:49, by: claude;
  owner: "looks very good, merge to main"). No build or tests on the merge
  (D-HUD-2). Not pushed.
