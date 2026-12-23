# Decisions - sky (owner task)

## D-SKY-1 - A sky picture behind the race (2026-12-23 00:23) - by: claude

- Owner, 2026-12-22: a picture of a blue sky with some clouds, drawn by the
  VDP2 while racing; the PC may be skipped. It is: the PC keeps the plain sky.
- Picture: tools/gen_sky.py (numpy, Pillow; same output every run) paints
  1024x256 with 255 RGB555 colours into assets/sky. 1024 columns are one turn
  of the camera, so nothing repeats on the way round; the bottom row stands on
  the horizon.
- Saturn (platforms/saturn/sat_sky.c): SKY.BIN goes from the disc to video RAM
  banks 1 and 2 at boot, its colours to colour RAM 256-511. NBG1, priority 1,
  behind VDP1. Scrolled by the camera's yaw and the horizon, magnified with the
  replay's zoom. The bitmap repeats downwards, so window 0 ends it at the
  horizon (WCTLA high byte 0x03 = shown inside, seen in Ymir).
- The back screen stays: the ground, and the plain sky if the file does not
  load (3 tries, 15 s at most).
- Off in the menus, on text pages (checks) and when the camera looks down.
- Video RAM left: half of bank 0 and most of bank 3. NBG2 is unused. Both
  matter for rain.
- A dark box (one VDP1 quad) behind the top line (replay text, START: CONTINUE,
  names): its yellow letters were hard to read over clouds.
- Measured in Ymir: 264,192 bytes in 950 ms, 1 try, 0 bad words, so the boot is
  about 1 s longer. Program 926,626 of 1,032,192 bytes, 105,566 free.
  Runner 8,3,12: 28 late pictures, as in D-CRR-13. 8,3,8: 23 late with and
  without the box. 7,0,1: 0 late, same as the PC.
- Checked: PC build, all 247 tests, 8 s launch (cb55ea2; sky-2 touches only
  Saturn code); pictures of race, bend, replay, top-down and menu. In a bend
  clouds and trees move by the same amount.
- Not checked: a real Saturn; the box behind the names and START: CONTINUE
  (same code, seen only behind the replay's text).

## D-SKY-2 - Merged into local main (2026-12-23 00:27) - by: claude

- Owner: "merge". Main had moved to e2e2034 (brake lights), so a merge commit,
  not pushed. No build or tests on the merge (D-HUD-2): sky and brake lights
  have not been built together yet.
