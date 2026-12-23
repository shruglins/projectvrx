# Decisions - reversed circuits (D-REV)

Owner 2026-12-23: only reversed circuits, part of the career instead of
repeating every circuit twice a year; no other unlockables. PC first.

## D-REV-1 - The segments are reversed, not the control points (2026-12-23 16:08) - by: claude

- vrx_track_init_reversed samples the circuit as always and then renumbers
  the segments in place (i -> count - i), turns the tangents and negates the
  banking. Same road to the bit, no extra memory (the Saturn has none).
  Segment 0 stays the start line.
- Racing line, grid, spawn, laps, barriers, road marks, TV and overview
  cameras, tunnels and bridges are made from the segments, so they follow.
- Features (jumps, whoops) are applied after the turn, on the same stretch of
  road but facing the new way: a kicker met from its short side would be a
  ramp about three times as steep.
- vrx_circuit_load stays forwards; vrx_circuit_load_direction takes the
  direction; vrx_track_reversed tells it. VRX_COURSE(id, reversed) is the
  shared key, circuit + 6 when reversed (VRX_COURSE_COUNT = 12).

## D-REV-2 - The scenery stays where it is (2026-12-23 16:08) - by: claude

Trees, gaps in the barriers for the rock, and lamp posts belong to a forward
segment and side; reversed they are mapped back to the same place.

## D-REV-3 - Career calendar (2026-12-23 16:08) - by: claude

- Each year: the three circuits forwards, then the same three reversed. The
  player knows a circuit before meeting it backwards.
- The save holds only the number of races done, so its format is unchanged
  and old saves load. A career saved mid-year keeps its results; the races
  still to come in the second half of the year are reversed.

## D-REV-4 - Where the player sees it (2026-12-23 16:08) - by: claude

- Arcade, PC: R on the circuit screen changes the direction (it covers all
  six); --reverse starts with it on. The key hint and the toggle appear only
  after vrx_menu_set_reversed, which the Saturn does not call.
- REVERSED on the career hub, the result headings, the weather screen and
  during the countdown. The replay stores the direction.
- Saturn: sat_game.c loads career races and replays in the shared direction.
  NOT BUILT.

## D-REV-5 - Checks (2026-12-23 16:08) - by: claude

PC build and ctest pass; existing pins unchanged. Suite "reversed": one lap
on all six circuits with the slow test driver and five opponents, all finish.
On Trial Mountain the last one is held up behind that driver and crosses the
line 55 ticks after it, so the test runs on up to 300 ticks for them.
