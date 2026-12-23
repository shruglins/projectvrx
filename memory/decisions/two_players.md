# Decisions - two players on a split screen (owner task 2026-12-23)

## D-TWO-1 - Race - 2026-12-23 16:09 - by: claude

- Owner: "add the 2 player mode", performance does not matter now, PC only.
- Two people and four opponents, six cars, three laps, both people at the
  back of the grid (player 2 one place ahead). Both have the full physics.
- Person 2 is car 1. Its vrx_sim_state belongs to the caller (vrx_two.h);
  opponent[0] mirrors it for contact, laps, places and drawing. vrx_race,
  the replay and the race hash are unchanged, and one-player races go
  through the same code as before (race_step with second == NULL).
- Over 5 s after both have finished, or 30 s after the first of the two.
  Ahead in the places then = winner. No replay (it records one input).

## D-TWO-2 - Menus - by: claude

- 2 PLAYERS on the main menu, greyed out unless vrx_menu_set_two_players
  (the Saturn does not call it). Car of player 1, car of player 2, then the
  arcade's circuit, time and weather; circuits both cars may race. Result:
  who won, both places, race again or main menu. Screens: vrx_menu_two.c.
- The main menu's spacing now follows from the number of items.

## D-TWO-3 - PC - by: claude

- platforms/pc/pc_split.c has its own loop; run_menu in main.c calls it and
  the menus come back afterwards. Player 1 above: W A S D, B looks back.
  Player 2 below: arrows, right Shift looks back. Enter pauses for both.
  Chase camera only.
- Each half is 240 rows cut out of a whole 640x480 picture, so the shape is
  right; the camera stands 1.25 times as far back so that the car fits.
  Two whole pictures are drawn per frame, nothing optimised.
- Both cars are heard (a second mixer in pc_sound.c); countdown and rain once.
- "--no-menu --two-players" starts such a race directly.
