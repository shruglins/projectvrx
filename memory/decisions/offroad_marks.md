# Decisions - road marks on the off-road circuits (owner task 2026-12-21)

Owner 2026-12-21: "There was a proposal you made to add more detail on
offroad circuits as a counterpart of what we did in asphalt circuits. It's
time to apply the proposal and consider if current approach covers cases
introduced by the sidewinder track". Proposal: Claude Doc "Road markings
for the off-road figure 8: proposal"
(https://claude.ai/artifact/MoNS9oM2seGnLVN3LZmX4D), its questions never
answered. Branch offroad-road-marks, from sidewinder-offroad-circuit
(needs the Sidewinder). Not merged, not pushed.

## D-OFFM-1 - What is painted (2026-12-21 14:42) - by: claude

- vrx_circuit.road_marks is now a kind: 0 none, 1 asphalt (D-MARK-1,
  unchanged, test circuit), 2 off-road (figure 8, Sidewinder).
  vrx_road_marks_init_circuit(kind, features, count) also reads the
  circuit's terrain features (D-SW-2).
- Off-road set, from the proposal's table, adapted:
  - tyre ruts (proposal "dirt everywhere"): a pair 1.6 m apart along a
    line that leans to the inside of curves (turn summed over 12 m either
    way), wobbling, one piece in five left out; none on gravel, the bridge
    deck or 6 m around the start line; darker (MUD_RUT) in mud;
  - slide marks: one pair where each curve starts and one where it ends
    (hairpins and loops);
  - kerbs (proposal "banked curves"): red and white blocks of 3 m on the
    inside of banked curves (figure 8 loops);
  - washboard (proposal "bumpy gravel straight"): the figure 8's gravel
    bumps are a 2-D pattern, so bands across would not sit on them; it gets
    loose-stone patches instead (GRAVEL_LIGHT). The Sidewinder's whoops
    are features, so each hump top gets a light band (DIRT_LIGHT);
  - new for the Sidewinder: light band on mounds of 0.5 m or more and on
    each jump's lip, three dark landing scuffs after each jump;
  - bridge (proposal): concrete deck, white edge lines, a dark joint at
    each 4-segment block end;
  - tunnel lamps: NOT done - they are wall geometry in vrx_object_quads,
    not paint; left for later.
- New colours at the end of vrx_color: RUT, MUD_RUT, DIRT_LIGHT,
  GRAVEL_LIGHT. VRX_ROAD_MARKS_MAX 576 -> 640 (Sidewinder 595, figure 8
  408).

## D-OFFM-2 - Drawing on relief (2026-12-21 14:42) - by: claude

- Marks follow the road: road_point now tilts with the banking; every mark
  is cut into pieces (at most 4 m) that stay within 3 cm of the road in
  height and 10 cm sideways (25 cm for slide marks), and never cross the
  end of a block of the raised stretch (a block is drawn with its cars).
- PC: unchanged (one model, depth buffer).
- Saturn: off-road marks are drawn with the road. vrx_road_marks_begin
  (window segment, -1 for the whole-circuit view) before
  vrx_road_quads_add; the road calls vrx_road_marks_range after each piece
  ahead of the car (far to near, so a nearer hill drawn later covers them),
  vrx_road_marks_tail for marks starting behind the car, and the raised
  blocks draw their marks only when seen from above (from below a deck is
  a ceiling drawn after the cars). Reach (m): ruts 20, slides 22, kerbs 20,
  bumps 35, stones 12, bridge 25; 4 m behind.
- tests/test_quads.c race pictures now include the marks; a road colour
  seen as another road colour is counted apart (edges: the PC lifts the
  road and each layer of marks, the Saturn draws only up to the reach) and
  must stay under 1 %: Sidewinder 62361, figure 8 54727 of ~7.8 M.

## D-OFFM-3 - Saturn cost (2026-12-21 14:42) - by: claude

Ymir, six-car 15 s start, same race as the PC in every case:
- Sidewinder (7,2,0): 26.4 ms avg (24.4 before), worst 32.5, 0 late.
- Figure 8 (4): 28.5 avg (27.4), worst 37.1, 5 late of 448 (max 3 ticks).
  This branch with the figure 8's marks switched off: 27.7 avg, 1 late:
  the packed start was already at the limit (D-S5-30); marks only within
  1 m still gave 4 late. Owner to choose: keep, thin the figure 8's marks,
  or four cars there (the allowed fallback).
- Test circuit (3): 22.5 avg, 0 late (asphalt marks unchanged).
