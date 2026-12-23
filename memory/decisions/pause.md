# Decisions - pause menu (owner task 2026-12-23)

Branch pause-menu, from local main c566780.

## D-PAU-1 - Continue, restart, quit - 2026-12-23 11:33 - by: owner (what), claude (how)

- Owner: "when pressing start during a race it should show 3 options:
  continue, restart, quit. if quit in career it should record the race as
  finishing in last place".
- START on the Saturn, Enter on the PC. The race, its clock and the rain
  stand still; the race sounds stop, the music plays on. B / Backspace is
  CONTINUE. After the finish START / Enter goes on to the result as before.
- RESTART works in the career too and counts nothing (the "no restart" of
  D-CRR-1 was Claude's reading, not the owner's). So a bad career race can be
  run again without a loss; told to the owner.
- QUIT: career = last place through vrx_career_race_end(retired), saved, then
  the result screen; arcade = the main menu; PC with --no-menu = the program
  ends.
- Gone, replaced by QUIT: Backspace twice (PC) and L + START (Saturn). START
  no longer restarts an arcade race on the Saturn; R on the PC still does.
  R in a career race on the PC restarted it by mistake; now it does nothing.
- Code: engine/graphics/vrx_pause.c (state), pause_draw in the PC's main.c,
  sat_hud_pause and race_paused on the Saturn.
- Checked: PC build, ctest (new test "menu: pause"), 8 s launch; clean Saturn
  build, 30,300 bytes of high work RAM free. Not checked: the menu on the
  screen of either machine (needs keys), the disc has not been run.
