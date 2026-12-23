# Track format (v1)

STATUS: v1 written 2026-12-18 in the S3b-1 decision pass (D-S3-12,
D-S3-13, D-S3-14 - see memory/decisions/s3.md). Binding for S3b-2..S3b-7
and for S3c (checkpoint consumption); changes must be recorded as
decisions.

Conventions: fx32 = Q16.16 int32 (docs/fixed_point.md); angles = 16-bit
wrapping turn units (1 turn = 65536); left-handed frame +X right / +Y up /
+Z forward (docs/coordinate_system.md). Track positions stay within
±2000 m.

## 1. Design: two layers (D-S3-12)

Spec section 9 - "editable source data -> compact runtime format" - splits
into two layers:

1. Editable source layer: a hand-written C table of closed-circuit spline
   control points (engine/world/). This is what a human (or a future
   editor) edits.
2. Runtime layer: a flat segment array generated at init by the spline
   sampler (section 4). Physics, rendering and future AI all read the
   runtime layer, so they cannot disagree (spec section 9).

v1 does no file I/O and no heap allocation: runtime data is generated in
memory from the in-repo control-point table (the engine core has no malloc
today and must stay Saturn-portable). The runtime struct layout was meant
to be the future binary layout, little-endian; D-S5-3 supersedes that: the
Saturn is big-endian, so exported files are big-endian, in a compact layout
(version 2) settled with S4 measurements. Nothing is exported in v1, so the
v1 code is unchanged. The spec section 9 PC track
editor + binary export ("recommended development tool") is deferred
backlog; the format below is designed so an exporter can target it
directly.

## 2. Editable source layer (control points)

A circuit is a closed loop of control points. Each control point:

| Field   | Type   | Units    | Meaning                                        |
|---------|--------|----------|------------------------------------------------|
| pos[3]  | fx32   | m        | point on the road centerline (elevation = pos[1]) |
| width   | fx32   | m        | full road width at this point                  |
| banking | fx_turn| turn u.  | banking here (+ = left edge raised, section 5) |
| surface | u16    | -        | surface enum index (section 6)                 |

Constraints: at least 3 control points; positions within ±2000 m; no
duplicate consecutive points; the loop closes last -> first.

## 3. Runtime format v1

### 3.1 Track header

| Field            | Type | Value                                          |
|------------------|------|------------------------------------------------|
| magic            | u32  | 'VRXT'                                         |
| version          | u16  | 1                                              |
| segment_count    | u16  | number of road segments (closed loop)          |
| checkpoint_count | u16  | number of checkpoints                          |

### 3.2 Road segment (spec section 9 field set, semantics pinned)

| Field        | Type   | Units   | Meaning                                              |
|--------------|--------|---------|------------------------------------------------------|
| center[3]    | fx32   | m       | road centerline point                                |
| tangent[3]   | fx32   | -       | unit forward direction (normalized, left-handed)     |
| width        | fx32   | m       | full road width; edges at center ± right*width/2     |
| banking      | fx_turn| turn u. | + = left edge raised (banks into a right turn)       |
| elevation    | fx32   | m       | terrain height under segment center; v1 = 0 (flat)   |
| friction     | fx32   | Q16.16  | effective grip multiplier; from the surface table    |
| roughness    | fx32   | m       | bump amplitude (S5-7, D-S5-21); 0 = smooth           |
| surface_type | u16    | -       | surface enum index (section 6)                       |
| barrier      | fx32   | m       | road edge -> barrier (S5-7, D-S5-21); default 9 m    |

S5-7 (D-S5-21): roughness and barrier come from an optional table
parallel to the control points (vrx_track_cp_ext, vrx_track_init_ext) and
interpolate across a span like the width. Without it every segment is
smooth with the 9 m barrier, exactly as before.

Closed loop: segment i connects to segment i+1; the last segment connects
to the first (index wraps).

### 3.3 Checkpoints

checkpoint_count u16 segment indices, sorted ascending, each in
[0, segment_count). Checkpoint 0 is the start/finish line (segment 0's
center is the start-line position). S3c consumes this list for lap timing;
the format stores indices only.

Generation emits four checkpoints: segments 0, n/4, n/2 and 3n/4 (D-S3-39).
They are ordered gates: a lap counts only when all of them are crossed
forward, in order, ending at checkpoint 0. A gate is crossed when the car's
nearest segment steps forward past its index, within width/2 + 9 m (the barrier) of the
centerline (engine/world/vrx_lap, D-S3-40).

## 4. Spline generation (D-S3-13)

- Uniform Catmull-Rom spline through the control points, closed loop
  (control-point indices wrap), interpolating: the curve passes through
  every control point.
- 16 samples per control-point span, uniform parameter t = k/16,
  k = 0..15 (span endpoint excluded - it is the next span's t = 0).
  Total segments = 16 * control-point count. Typical control-point spacing
  50-150 m gives ~3-10 m segments; a ~30-point circuit -> ~480 segments.
- Sample tangent = spline derivative, normalized (fx_vec3_normalize).
- Field interpolation across each span (D-S3-15): width interpolates
  linearly (fx32); banking interpolates linearly in turn units (integer
  lerp, round-to-nearest, wrapping at 2^16 - no shortest-arc handling,
  authored banking values are small); surface is NOT interpolable (u16
  enum) and is piecewise constant per span: all 16 samples of span i
  carry the span-starting control point's surface. The center height
  comes from the interpolated control-point positions.

## 5. Banking sign convention

Positive banking raises the LEFT edge of the road (looking along +tangent,
+Y up). A positive-banking segment therefore supports a right turn
(positive yaw, nose toward +X): the surface normal tilts toward +X and
supplies centripetal force.

Edge computation: right = fx_cross(tangent, +Y) using the binding
left-handed cross product (docs/fixed_point.md), which yields +X when
tangent = +Z. Edges = center ± right * width/2, rotated by the banking
angle around the tangent.

S5-7 (D-S5-20): until then the mesh builder raised the +X (right) edge for
+ banking, the opposite of this section, and negative banking blended the
long way round; no circuit had banking. Both are fixed: the mesh and the
physics ground (height at lateral l = centre - l * tan(banking)) follow
this section.

## 6. Surface enum (spec section 9 table)

| Index | Surface     | Grip multiplier | fx32 (Q16.16) |
|-------|-------------|-----------------|---------------|
| 0     | dry asphalt | 1.00            | 65536         |
| 1     | wet asphalt | 0.70            | 45875         |
| 2     | grass       | 0.45            | 29491         |
| 3     | gravel      | 0.55            | 36045         |
| 4     | kerbs       | 0.85            | 55706         |
| 5     | dirt        | 0.70            | 45875         |

Dirt added in S5-8 (D-S5-23); its colour is VRX_COLOR_DIRT
(vrx_surface_color), the others stay VRX_COLOR_ROAD + index.

In rain and heavy rain (vrx_weather.h, D-RAIN-2) the road is generated with
other multipliers: asphalt 0.70 / 0.58, grass 0.30 / 0.25, gravel 0.50 /
0.45, kerbs 0.50 / 0.42, dirt 0.55 / 0.47, mud 0.38 / 0.32. Set the weather
before vrx_circuit_load.

Multipliers are engine constants (gameplay tuning starting points, spec
section 9), not per-file data - tuning changes go through code + tests.
v1 surface detection (D-S3-14): on road (|lateral offset| <= width/2) the
surface is the segment's surface_type; off road it is grass (index 2)
until shoulder surfaces exist (S3b-4).

mu reaches the tyre model via the mu argument of vrx_phys_tyre_solve
(today VRX_PHYS_MU_DEFAULT at engine/core/vrx_sim.c:155); wiring is
S3b-4/S3b-5 - no physics retune (mu is already a tyre-model parameter,
D-S2c-3).

## 7. Collision model (D-S3-14)

Segment-based, no signed-distance field, no spatial grid:

- Nearest segment to the car via a windowed search around the previous
  frame's segment (~±8 segments, widen on failure) -> lateral offset from
  the centerline.
- On/off road from |offset| vs width/2 (section 6).
- Boundary (spec 14 criterion 6, "the car cannot drive off indefinitely"):
  a barrier on both sides, 9 m beyond the road edge (S5-7: the segment's
  barrier field, D-S5-21), measured as XZ distance
  from the centreline (vrx_track_barrier, D-S3-34). The car's outline (nose
  + four corners) is pushed back to the line and takes a planar impulse,
  so a hit also turns the car along the wall (engine/physics/vrx_barrier,
  D-S3-35).

The same runtime segments feed physics, rendering (S3b-3) and future AI,
so visual and collision geometry cannot disagree (spec section 9).

## 8. Derived content (not stored)

Spec section 9 "generate or provide" list, mapped to v1:

- Left/right road edges: computed from center/tangent/width (section 5).
- Road surface polygons: per-segment quads from consecutive edge pairs
  (S3b-2 generation, S3b-3 rendering).
- Surface properties: section 6.
- Checkpoints / lap timing: section 3.3 (timing logic: engine/world/vrx_lap).
- Curbs and barriers, terrain: not in the v1 format (barrier: section 7;
  drawn scenery: engine/world/vrx_scenery, D-S3-47).
- Racing line and one overtaking line: S5 (D-S5-2), generated from the
  segments at track load, never stored in the track data.

## 9. Out of scope for v1

- File I/O, binary track files, track editor (deferred; section 1).
- Multiple tracks / track selection: S5-8 adds the circuit table
  (engine/world/vrx_circuits, D-S5-24) and the off-road figure 8
  (engine/world/track_offroad_8, D-S5-23); one circuit is loaded at a
  time.
- Per-segment friction overrides (friction is always the surface-table
  value in v1).
- (Done in S5-7, D-S5-20/21: physics ground height, slope, banking and
  bumps from roughness, via vrx_track_ground_at.)
- Wet/dry weather variation (wet asphalt exists in the enum for future
  use).
- Kerb strips as separate geometry (kerbs enum value exists for future
  use).

## 10. Where the code lives (S3b-2+)

- engine/world/vrx_track.h/.c - runtime format structs, init/generation
  from the control-point table, queries (nearest segment, surface lookup).
- engine/world/vrx_track_mesh.h/.c - road-mesh builder (S3b-3, D-S3-17):
  pure fx32 closed-loop quad mesh over the segments (left/right edges,
  banking applied); the render core converts it to small3dlib units and
  adds the render-only lift/colours (D-S3-18).
- engine/world/track_circuit_v1.h - circuit control-point table: the
  final Prototype 01 test circuit (spec section 14) is in place since
  S3b-7 (D-S3-23) - a stadium "0" (two 120 m straights + two R = 40 m
  curves, 16 control points -> 256 segments, constant width 12 m),
  cp0 at the world origin with tangent +Z so the car spawns on the
  start/finish line.
- engine/physics/vrx_barrier.h/.c - the car's response to the barrier.
- Tests: tests/test_track.c (generation sanity, mesh, surface detection) and
  tests/test_collision.c (S3b-6: whole-circuit geometry, barrier query,
  containment).