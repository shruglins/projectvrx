# Decisions - road marks (owner task beside S5)

Owner 2026-12-20 22:00: "add road markings ... like Virtua Racing": white
edge lines and a dashed centre line, skid marks in random directions right
before, during and after each curve, patched asphalt in other greys. Test
(asphalt) circuit only, PC and Saturn; propose ideas for the figure 8.

## D-MARK-1 2026-12-20 23:29, by: claude
Marks are flat quads lying on the road, built once per circuit by
engine/graphics/vrx_road_marks.c (fixed point, shared by PC and Saturn,
seeded LCG so both get the same marks). Layers: patches (0), lines (1),
skid marks (2). A circuit opts in with vrx_circuit.road_marks (test circuit
1, figure 8 0); circuits with relief never get marks. Looks only, physics
never reads them. 520 marks on the test circuit (cap 576). New colours at
the end of vrx_color: ROAD_LINE, SKID, PATCH_LIGHT, PATCH_DARK.
Values: edge lines 0.30 m wide, 0.35 m inside the edge; dashes 0.20 m,
two segments on, two off (~3.8 m); skid pairs 1.5 m apart, 6-23 m long,
up to 3 m sideways drift, one every 2-5 segments from 12 segments before a
curve to 12 after; patches 5-16 segments, full width, a half or the middle,
none near the start line.

## D-MARK-2 2026-12-20 23:29, by: claude
PC: one extra small3dlib model (VRX_MODEL_MARKS), each layer lifted 2 cm
above the one below over the lifted road; marks cut into ~2 m pieces and
culled like the scenery (a thin quad wrapping behind the camera drew a
white band across the picture). Saturn: on a flat circuit no two pieces
of road overlap on screen, so all marks go after the whole road and before
the objects. Corners are shared and moved once per picture; marks are
looked up by layer and 16-segment bucket; off-picture marks are rejected
on their centre and radius; lines 48 segments ahead, dashes 32, skids 24.

## D-MARK-3 2026-12-20 23:29, by: claude
Measured on Ymir (normal disc, 352x240). Six-car start, test circuit,
runner command 3: all 18.9 -> 22.4 ms avg, 23.2 -> 25.7 max, 0 late, race
same as the PC. One lap alone (command 2): 15.6 -> 19.3 avg, 20.0 -> 23.8
max, same as the PC. About 15 us per mark corner on screen (~190 corners
per picture on a lap). Figure 8 untouched; proposal for it in the Claude
Doc "Road markings for the off-road figure 8: proposal"
(https://claude.ai/artifact/MoNS9oM2seGnLVN3LZmX4D).

## D-MARK-4 2026-12-21 00:17, by: claude
Owner 2026-12-21: "it's good, only there's too many skidmarks, remove one
third of the existing ones and we're good to go". Every third skid mark is
taken away after it is made, so the others keep their places (472 marks).
Saturn six-car start 22.0 ms avg, 25.7 max; lap 18.8 avg; both same as the
PC. Branch merged with main (pre-race menus: palette entries after the
menu colours), PC ctest and Saturn commands 2 and 3 green again, then main
fast-forwarded to it. Not pushed.
