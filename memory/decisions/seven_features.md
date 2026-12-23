# Decisions - the seven features together (owner task 2026-12-23)

Owner: "combine all seven on one branch and then create the saturn build so i
can test it". Branch seven-features, from local main 2126889.

## D-ALL-1 - What was joined - 2026-12-23 16:27 - by: claude

- Merged: reversed-circuits, saved-records, blob-shadows, manual-transmission,
  ghost-car, split-screen, presentation-screens (D-REV, D-REC, D-SHD, D-TRN,
  D-GHO, D-TWO, D-SHOW).
- Main menu: ARCADE, TIME TRIAL, 2 PLAYERS, CAREER, RECORDS, OPTIONS.
- Records and ghosts use VRX_COURSE with the direction of the loaded track.
- Manual gears hold in time trial and for both players: player 1 E up, F
  down; player 2 O up, L down.
- Shadows in both halves of the split screen and in the demo; none for a
  ghost. Going to the menus clears the ghost and the shadows.

## D-ALL-2 - Time trial laps on the records - 2026-12-23 16:27 - by: claude

- The best lap driven in the session goes on the arcade lap list, with the
  name screen after QUIT. Not race->lap's best: that starts as the ghost's
  stored time and would be entered again every time. Two-player races do not
  count for the records.

## D-ALL-3 - Checks and the Saturn - 2026-12-23 16:27 - by: claude

- PC build, all 302 tests (run in parallel parts of vrx_tests, all exit 0),
  8 s launches of --two-players, --time-trial --reverse and --demo.
- Saturn build: 8,508 bytes of high work RAM free (16,588 before). Ymir: main
  menu and 8 s of a six-car race on the test circuit, 0 of 241 pictures late.
- On the Saturn only the reversed career races are there. Time trial, 2
  players and records are greyed, gears say PC ONLY, no shadows, no intro,
  demo or podium: they are not wired there.
- Not checked: any of it with keys or a pad, a reversed race on the Saturn.
