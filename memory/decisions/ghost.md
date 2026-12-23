# Decisions - time trial and ghost car

Branch ghost-car, from local main 2126889. PC only for now (owner).

## D-GHO-1 - Time trial - 2026-12-23 16:11 - by: owner (what), claude (how)

- Owner: a time trial mode with a ghost car replaying the player's best lap
  per circuit (item 1 of the list of 2026-12-23).
- TIME TRIAL on the main menu, then the arcade's car, circuit, time and
  weather screens. One car, 3 s countdown, laps without an end
  (vrx_race_set_endless: laps = 0); QUIT in the pause menu leaves to the main
  menu. R, C and M work as in arcade. No replay is offered.
- The HUD shows LAP n and no place; BEST starts as the stored best lap.
- Greyed out unless the backend calls vrx_menu_set_time_trial: the Saturn
  does not.
- PC arguments: --no-menu --time-trial.

## D-GHO-2 - What a ghost is - 2026-12-23 16:11 - by: claude

- Poses, 15 a second, interpolated; not a replay of inputs. It cannot touch
  the player and survives changes of the physics. The tick every segment was
  reached is kept too, for the time difference.
- One ghost for each course, car and weather (dry, rain, heavy rain): grip and
  cars differ too much to share. Night is dry with the same physics, so it
  shares the dry ghost.
- Course = circuit + 6 when reversed (VRX_GHOST_COURSE). This branch only uses
  0..5; start_race in the PC's main.c passes reversed = 0.
- Files: %APPDATA%\ProjectVRX\ghosts\course<c>-car<k>-weather<w>.sav, with
  version, key and checksum. A hash of the road's centre line is inside: when
  a circuit changes, its old ghost and best lap are not used any more.
- Laps over nine minutes are not kept.

## D-GHO-3 - The picture - 2026-12-23 16:11 - by: claude

- Pale blue and translucent: drawn after everything else (after the night's
  light too, so it is always seen) with the depth of the finished picture,
  mixed with a copy of it. It fades out within 5 m of the player's car.
- The difference to the ghost at every new segment of the track, green when
  ahead, red when behind; after a lap its difference to the best for 3 s, and
  BEST LAP for a new one.
- vrx_render_set_ghost uses the last opponent's place in the renderer.
- On the Saturn it would need: the ghost's memory in low work RAM (24 bytes a
  pose, 360 bytes a second), VDP1 half transparency or a mesh, and a place in
  the backup RAM, which is too small for many ghosts.

## D-GHO-4 - Checks - 2026-12-23 16:13 - by: claude

- PC build, ctest (new suite "ghost", "menu: time trial"), 8 s launches of the
  menus and of --no-menu --time-trial with an empty save folder.
- Not checked: a driven lap, the ghost and its file in the real game (needs
  keys: the owner's drive), night and rain, the Saturn build.
