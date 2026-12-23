# Decisions - saved records (owner task 2026-12-23)

Branch saved-records, from local main 2126889. PC only for now.

## D-REC-1 - Records table and its save - 2026-12-23 16:03 - by: owner (what), claude (how)

- Owner picked "saved best-lap and race records per circuit, with name entry
  and a records screen" from the feature list; PC version only.
- `engine/career/vrx_records.c`: five best laps and five best race times per
  course, each with a name of five characters and the car.
- course = circuit + (reversed ? VRX_CIRCUIT_COUNT : 0), so the reversed
  circuits have their places from the start.
- Race time: from GO to the player's finish, default number of laps only.
- Weather and night share the lists: they are slower, never faster.
- PC file `%APPDATA%\ProjectVRX\records.sav`, version and checksum. It holds
  the number of circuits, so a save still loads after circuits are added at
  the end of the list.
- `vrx_records_submit_lap` takes a lap from anywhere (time trial).

## D-REC-2 - Career times have lists of their own - 2026-12-23 16:03 - by: claude

- Bought upgrades make a career car faster than any arcade car. On one list
  the career would push out every arcade time for good.

## D-REC-3 - Screens, and when a time counts - 2026-12-23 16:03 - by: claude

- `engine/graphics/vrx_menu_records.c`. RECORDS on the main menu: left/right
  the circuit, up/down arcade or career. A reversed circuit shows once it has
  a time. Greyed out where the backend gives no table (the Saturn).
- The times go on the lists as the race ends, under the last name used; the
  name screen then only renames them. So closing the game there loses nothing.
- Laps of a race that is given up count, with the name screen. A restart (R,
  or the pause menu), C, M or closing the game keeps them under the last name
  without asking. No records with --no-menu.
- The main menu's rows now fit between the title and the keys for any number
  of items.
- Saturn: both new files are in its Makefile because the shared menu calls
  them; no Saturn build was made. To do there: a table (about 3 KB), its save,
  and vrx_menu_set_records.
- Checked: PC build, ctest (all, with five new tests), two launches of 8 s
  (menus and --no-menu). Not checked: the screens on a real picture, a driven
  race, the Saturn build and its size.
