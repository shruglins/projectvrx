# Decisions - pre-race menus (owner task 2026-12-20)

Format: D-MENU-<n> | date | by | decision | rationale.

## D-MENU-1 - Scope from the owner (2026-12-20 23:28) - by: claude

Owner (project chat 2026-12-20 22:21, mockups approved 22:25, "start
implementing the menus"): before the race, three screens.
1. Main: title PROJECT VRX; ARCADE, CAREER, OPTIONS. Career and options are
   shown but cannot be picked for now.
2. Arcade, car: the three cars side by side, each in a square, black by
   default, yellow when selected.
3. Arcade, circuit: three squares with the track line of each circuit, same
   colours; the third is empty (two circuits exist). Picking a circuit
   starts the race.
Both the PC and the Saturn (352x240). The Saturn race frame time must not
change (measure it); the physics stays on the second CPU.

## D-MENU-2 - Car names (2026-12-20 23:28) - by: claude

Owner: show "autobhan 3", "henry f", "bird roadster" instead of the real
names. Read "autobhan" as a typo for "Autobahn 3" (said so to the owner).
vrx_car_model_name now returns Autobahn 3 / Henry F / Bird Roadster
everywhere (menu, Saturn name line, PC console); the source comments keep
the real cars the shapes were taken from.

## D-MENU-3 - How the menus are built (2026-12-20 23:28) - by: claude

- One portable module, engine/graphics/vrx_menu.c/.h, in vrx_render (PC)
  and the Saturn disc: the state machine (screens, cursor, picks), the
  names, and the LAYOUT as a list of draw items (fill, frame, text, car,
  track line) computed for any screen size. The PC (640x480) and the
  Saturn (352x240) only turn the items into pixels, so both menus look the
  same and the tests cover the logic and the layout.
- Menu colours are new palette entries at the end of vrx_palette (older
  numbers unchanged), so the Saturn's VDP1 colour table has them.
- Cars are the real flat-shaded models, each drawn with its own camera
  into its square; the selected car turns slowly. Track lines are the
  circuit's control points through a Catmull-Rom curve, fitted to the
  square.
- PC: overlay primitives plus one small render per car. Saturn: VDP1 quads
  for fills, frames, track lines (thin quads) and cars (vrx_car_quads_add,
  moved to the square); text on the VDP2 NBG0 bitmap with the HUD's font,
  written only when the screen or the selection changes.
- Input: PC arrows/WASD move, Enter/Space confirm, Backspace back (Esc still
  quits). Saturn pad: D-pad moves, A, C or START confirm, B back.
- The menu runs before game_init: the race loop and the second-CPU physics
  are not touched. The runner commands 1..5 skip the menu as before.

## D-MENU-4 - Checks (2026-12-20 23:55) - by: claude

Branch prerace-menus (worktree .worktrees/prerace-menus), commit 8ad40d2.
Not merged, not pushed: waits for the owner.
- PC: build OK, ctest 1/1 passed; vrx_tests 20 suites, suite 20 (menu: 6
  tests) passes. build/vrx.exe opens on the main menu (window picture
  taken; no keys sent, owner rule).
- Saturn: disc builds; runner on a disc built from main (fc96df2, worktree
  .worktrees/_menu_base) against this branch, normal discs:
  | command | race | all avg ms | all max | CPU 2 avg | late |
  |---|---|---|---|---|---|
  | 3 test circuit | 873d4c00 | 18.93 -> 18.94 | 23.2 -> 23.3 | 7.70 -> 7.72 | 0 -> 0 |
  | 4 figure 8 | b59f2d76 | 27.20 -> 27.22 | 33.9 -> 34.0 | 10.76 -> 10.80 | 0 -> 0 |
  Same as the PC both times. Through the menus (command 6,3,0,0 and
  6,3,2,1: Bird Roadster on the figure 8) the race gives the same hashes
  and times (18.94 / 27.29 ms avg).
- Menu pictures on the Saturn: CPU 1.5 ms avg on the main screen, 6-8 ms
  with the cars or the track lines, 18-20 ms on a picture that rewrites the
  text; VDP1 at most 2.2 ms; at most 200 quads. Never late at 30 FPS.
- Pictures: .worktrees/_menu_preview/pc_*.png (tools/menu_preview.c) and
  saturn/m0-14s.png, m11-14s.png, m201-18s.png (runner -ShotAt).

## D-MENU-5 - Accepted and merged (2026-12-20 23:59) - by: claude

Owner: "looks good, merge to main". main fast-forwarded fc96df2 -> 28c1f52
(checked out in .worktrees/_menu_base). Not pushed: the owner asked for the
merge only. Saturn disc built from main: runner 6,3,2,1 same as the PC
(race b59f2d76).
