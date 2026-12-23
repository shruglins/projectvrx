# Decisions - all new features on the Saturn (owner task 2026-12-23)

Owner, on the proposal: free the fast memory, then "keep implementing the
other features"; split screen "4 cars at least and check performance later";
ghosts of the last three combinations "ok"; "gear up should be directional pad
up and gear down should be directional pad down". Branch saturn-features, from
seven-features 97366a5.

## D-LOW-1 - A second file for the slow memory - 2026-12-23 17:23 - by: claude

- Menus, career, records, saves, circuit data and set-up code are linked into
  low work RAM (sat_low.x) and read from LOW.BIN on the disc at the start
  (sat_low.c, five tries, checked). Fast memory free: 8,508 -> 117,756 bytes;
  97,544 with everything below. Low work RAM free: 357,008.
- New cold files go in LOW_SRCS of the Makefile. Nothing every race picture
  reads belongs there, and SCU DMA must never touch it. The circuit raced has
  its scenery tables copied to fast memory.

## D-SFT-1 - Arcade extras - 2026-12-23 17:23 - by: claude

- X on the circuit screen turns the circuit round. MANUAL in the options:
  D-pad up / down shift. Records with the name screen as on the PC,
  VRXRECORD01, 2.4 KB. Car shadows as VDP1 mesh quads, one quad from 20 m on,
  none at night; no tree shadows.

## D-SFT-2 - Intro, title, demo, podium - 2026-12-23 17:23 - by: claude

- The words are VDP1 quads (sat_text.c). The intro shows one circuit, not the
  PC's three: a circuit takes about 7 s to load (measured: 2.4 s track, up to
  4 s racing line), as before this work. Demo after 25 s without a button.

## D-SFT-3 - Time trial and ghosts - 2026-12-23 17:23 - by: claude

- The ghost is the other car drawn as a mesh, hidden within 1.5 m. Small save:
  five poses a second, 30 bytes a second, about 1.4 KB for a 45 s lap, within
  half a metre of the real one; laps over 134 s are not saved. VRXGHOST_01..03,
  the oldest is replaced. Saved on leaving the time trial.

## D-SFT-4 - Two players - 2026-12-23 17:23 - by: claude

- Two people and two opponents. Each half is a window (VDP1 user clipping) on
  rows 77..196 of a whole picture; CPU 1 draws both, CPU 2 runs the ticks.
  Always 352x240. First 10 s on Maple Valley: 213 pictures in 10 s, so about 21
  a second; race speed stays right. Speed is for later (owner).
- Player 2 has pad 2; both pads work the menus. Player 2's sounds are on SCSP
  slots 18..31.

## D-SFT-5 - Runner command 9 - 2026-12-23 17:23 - by: claude

- 9,kind,circuit,seconds,night: 0 two players, 1 time trial, 2 intro, 3 title,
  4 demo, 5 podium, 6 the saves (ghosts and records stored and loaded in the
  runner's copy of the backup RAM).

## D-SFT-6 - Checks - 2026-12-23 17:23 - by: claude

- PC build, all 303 tests, 8 s launch. Saturn build. Ymir: normal start to the
  title, menu, options, demo, podium, race with replay (0 late, same again),
  two players by day and night, time trial of a lap (0 late), the saves.
- Not checked: anything pressed on a pad (gears, X, name entry, second pad,
  pause in the split screen), the career and options saves, a reversed race
  on the Saturn, a real Saturn.
