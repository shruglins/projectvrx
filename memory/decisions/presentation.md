# Decisions - presentation screens (owner task 2026-12-23, item 10)

Branch presentation-screens from local main 2126889. PC only for now; no
announcer voice (owner).

## D-SHOW-1 - Intro and title screen - 2026-12-23 16:05 - by: claude

- With the menus on, the game opens with three 4 s shots of races on the
  Sidewinder, Trial Mountain and Maple Valley from the replay's cameras,
  PROJECT VRX coming in over the last. Then the title screen, the race going
  on behind it, PRESS ENTER. Any key skips the intro to the title.
- platforms/pc/pc_show.c runs the loops with its own race and scenes, so the
  game's race, replay, career, options and song turn are not touched. The
  portable part is engine/graphics/vrx_show.c, not in the Saturn Makefile.
- --no-menu skips all of it.

## D-SHOW-2 - Demo - 2026-12-23 16:05 - by: claude

- 25 s without a key on the title or the main menu: a dry daylight race of
  six for a minute, the next circuit each time, DEMO on it, race music but no
  car sounds (vrx_sound.h hears everything from car 0). Any key, Esc too,
  goes back to the title. The argument --demo starts with it.
- The cameras follow opponent 5, the fastest, from the back of the grid. Car
  0 is driven along the racing line by vrx_show_drive at 0.85 of its speed.
- Races are shown from 5 s after the start.

## D-SHOW-3 - Podium - 2026-12-23 16:05 - by: claude

- After a finished arcade or career race, before the result: the first three
  cars on steps, names from vrx_career_driver, the player's place. Enter or
  Backspace goes on, or 12 s. The race's music plays on. No podium after QUIT.
- Places are race->order when the race is left, as the career counts them.

Checked: PC build, ctest (3 new tests), launches with --demo (8 s) and
with the intro to the title (16 s), one picture of each and of the podium.
Not checked: the keys, the podium after a driven race, the sound.
