# Decisions - manual or automatic transmission (owner task 2026-12-23)

Format: D-<id> | date | decision | rationale. PC only; the Saturn shows the
option greyed ("PC ONLY").

## D-TRN-1 - Option, keys, save - 2026-12-23 16:04 - by: claude

- OPTIONS has a second setting, AUTOMATIC GEARS or MANUAL GEARS, automatic at
  first; it holds for arcade and career. A backend switches it on with
  vrx_menu_set_transmission; without that it reads "TRANSMISSION, PC ONLY".
  The words "TRANSMISSION: AUTOMATIC" do not fit the box, so the line under it
  names the setting and the keys. On the PC the options open on this setting.
- Keys: E up, F down. Both lie beside D, free, reached with the index finger
  while W or S stays down. Q and R beside W are quit and reset.
- vrx_options save version 2: byte 6 = manual. Version 1 loads as automatic.
  The PC now keeps its options: %APPDATA%\ProjectVRX\options.sav,
  platforms/pc/pc_options.c.
- Saturn: not wired. Its race steps on the second CPU with only the pedals in
  the job, and the replay loop is its own; that is more than two buttons.
  Needed there: buttons, the shift in the physics job, record/replay calls,
  vrx_race_set_manual, vrx_menu_set_transmission.

## D-TRN-2 - How the manual gearbox behaves - 2026-12-23 16:04 - by: claude

- vrx_sim_state gets manual and shift (one request, used up by the next step).
  Not in vrx_state_hash; vrx_sim_input unchanged. With manual off the step
  takes the same path as before.
- Grid: first gear; key presses in the countdown are ignored.
- Rev limiter: in gears 1 to 4 no drive at 6500 rpm or above. Not in fifth,
  where the automatic has none either, so top speed is the same.
- Up is always possible. Down is refused when the lower gear would turn the
  engine over 6500 rpm.
- Nothing stalls. The gear stays when the car stops; a high gear pulls away
  slowly.
- Reverse as with the automatic: hold the brake at a standstill, from any
  gear. No shifting in it; the car leaves it in first.
- Opponents have no gearbox; nothing changes for them.

## D-TRN-3 - Replay - 2026-12-23 16:04 - by: claude

- The mode is part of the race on the grid, which the replay keeps. A gear
  change is a word of its own in the run list (input codes 12 and 13, which no
  pedals or steering use, without ticks), before the tick it happens in. No
  more memory, automatic races are recorded as before.
- Whoever plays a recording gives vrx_replay_shift to vrx_race_shift after
  vrx_replay_next.

## D-TRN-4 - HUD - 2026-12-23 16:04 - by: claude

- The red gear and bars from 5500 rpm on are the shift cue. Off in fifth with
  the manual, where there is nothing to shift to.

## D-TRN-5 - Checks - 2026-12-23 16:11 - by: claude

- PC build and ctest green, all pins unchanged. New tests: gears, limiter,
  refused downshift, reverse, pulling away in fifth (test_tune); a manual race
  replays to the same hash and bytes (test_replay); menu and old saves
  (test_menu). 8 s launches with a manual options.sav, with and without menus.
- Not checked: the keys and the feel (owner's drive), the Saturn build.
