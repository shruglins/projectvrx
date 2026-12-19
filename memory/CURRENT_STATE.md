# CURRENT_STATE - Project VRX

Last updated: 2026-12-19 21:18 (session 25 - car physical-element
visualization COMPLETE: code committed 0db3646, all gates green, visual
verification done; pre-existing ground-quad near-plane artifact found
and recorded as D-S3-30, NOT fixed here. NO ACTIVE TASK - owner visual
check + next-task pick pending.)

## Where we are
M3 / S3a (renderer foundation) is CLOSED - do not reopen (checkpoint
memory/checkpoints/2026-12-18_0955_S3a_complete.md). S3b (track
generation) runs in task-per-session mode (PROTOCOL v7 / D-MEM-6): one
item per session, one code commit per item, stop after the handoff
write. The 7 items are numbered S3b-1..S3b-7 in
docs/tasks/S3_pc_renderer.md.

S3b progress:
- S3b-1 DONE (commit a3cc09c): decision pass D-S3-12..14 (format v1
  two layers, closed Catmull-Rom 16 samples/span, segment-based
  collision) + docs/track_format.md. No code (by design).
- S3b-2 DONE (commit 5307fae): engine/world/vrx_track.h/.c runtime
  format + static singleton generation + uniform closed Catmull-Rom
  sampler; provisional 16-point ellipse circuit (track_circuit_v1);
  test suite 11. Decisions D-S3-15..16. Note: fx_vec3_len_sq saturates
  above ~32768 m^2 - the sampler's vrx_track_normalize_safe pre-shifts.
- S3b-3 DONE (commit f5c0c90): road mesh via the S3a interface
  (engine/world/vrx_track_mesh.h/.c, D-S3-17; scene .draw_track,
  D-S3-18). Checkpoint memory/checkpoints/
  2026-12-18_2246_S3b3_complete.md.
- S3b-4 DONE (commit 23edc7a, 2026-12-18 session 21): per-surface mu
  groundwork. Checkpoint memory/checkpoints/
  2026-12-18_2319_S3b4_complete.md. Decisions D-S3-19..21.
  * vrx_track_detect(pos, hint, &hit) in engine/world/vrx_track.c
    (D-S3-19): STATELESS windowed nearest-segment query - the CALLER
    owns the hint. +/-8 segment window (loop-wrapped, ascending index
    = deterministic ties), slab-clamped closest point, INT64 XZ
    distance ranking (fx_vec3_len_sq saturates > ~32768 m^2), 64 m
    margin -> full rescan on a stale hint. On-road (|lateral| <=
    width/2, mesh-builder right frame) -> segment surface_type;
    off-road -> VRX_SURFACE_GRASS (D-S3-14). friction =
    vrx_surface_friction[surface_type]. Rejections: no track, NULL
    pos/out, hint >= count (negative hint = full scan).
  * vrx_sim_state gains int16_t track_hint + uint16_t surface
    (D-S3-20); vrx_sim_reset's memset clears both (surface 0 = dry =
    VRX_PHYS_MU_DEFAULT -> cleared state == "no track"). vrx_sim_step
    detects on the PRE-integration position and passes hit.friction as
    the mu argument of vrx_phys_tyre_solve; no track ->
    VRX_PHYS_MU_DEFAULT, bit-identical no-track path. NO physics
    retune (D-S2c-3). Purity note recorded in D-S3-20: step reads the
    immutable-after-init singleton (D-S3-18 coupling class).
  * Tests (suite 11 only, D-S3-21): track_surface_detect (rejections,
    on-road/off-road/wrap/stale-hint) + track_grass_reduces_grip
    (brake 10 m/s -> stop, dry vs grass; measured+pinned road 5.96 m /
    grass 11.09 m, ratio 1.86 ~ 1/0.45; sim `surface` field proves
    wiring). Probe detour documented in the checkpoint: an
    acceleration-run variant was torque-limited at low speed (11% gap
    in 1.5 s) and the circuit's first span curves away - braking is
    friction-limited on both surfaces, use braking for grip checks.
- S3b-5/S3b-6 DEFERRED to backlog (D-S3-22, owner directive 2026-12-18):
  boundary collision and the geometry/collision test suite stay open
  S3b exit criteria but are not done now. Consequence: the car can drive
  off the track indefinitely; grass mu (S3b-4) is the only off-track
  effect. S3b-5's design context (clamp vs impulse, frozen-physics
  constraints, brake-hold ordering, D-S3-19/20 wiring) is preserved in
  this file's git history (session-21 handoff) and gets its own decision
  pass when un-deferred.
- S3b-7 IN PROGRESS (decision pass D-S3-23..24 recorded 2026-12-18
  23:49): Prototype 01 test circuit = stadium "0" (owner: "really
  simple... two straight lines and 2 curves"): two 120 m straights
  (x = 0 / x = -80) + two R = 40 m curves, 16 control points -> 256
  segments (sampling unchanged), constant width 12 m, banking 0, all
  dry asphalt. cp0 = world origin with tangent +Z -> the car (spawned
  at the origin by vrx_sim_reset) starts ON the start line facing the
  direction of travel; same table slot (track_circuit_v1.h/.c, symbol
  unchanged). Python probe: lap 489.48 m, min curvature radius
  22.75 m, no self-intersections, spacing 1.78-2.05 m. Drivable check
  is OWNER-RUN (keyboard injection blocked); agent-side evidence =
  new suite-11 shape test (spawn-on-road, length band [440, 540] m,
  per-segment |cross| <= 0.09 pins min radius >= ~19.8 m). Known
  limitation stated not hidden: no boundary containment (D-S3-22),
  grass mu is the only off-track effect, R resets.
- S3b-7 code COMMITTED (2d099ec, 2026-12-19 session 24): the dead-session
  WIP tree held exactly the recorded next action; re-verified before
  commit (build clean, 163406 checks / 0 failures, suite 11 = 7,
  ctest 1/1, Linux cross-build clean). Checkpoint: memory/checkpoints/
  2026-12-19_2009_S3b7_code_committed.md. Task-doc box stays UNCHECKED
  until the owner runs the drivable check (W/S/A/D, R resets,
  build/vrx.exe).

## Active task: NONE (car visualization CLOSED, commit 0db3646)

Car physical-element visualization (owner directive D-S3-25): DONE,
commit 0db3646 (2026-12-19 session 25). CoM-origin car mesh (fixes the
0.45 m floating-box bug), 4 hex-prism wheels (64 verts / 104 tris, one
car model), per-part palette by triangleIndex range (body+nose red,
tyres near-black - outside the suite-10 detection bands), scene gains
car_steer / wheel_suspension[4] / wheel_speed[4] / sim_tick, steering
in body space, visual-only wheel-spin accumulator (reset on tick
regression + init), main.c scene_from_sim wiring. Struts were dropped
mid-implementation: the hex wheel surrounds them, so they can never be
seen (suspension is visualized by wheel-centre travel); recorded in
D-S3-28. Suite-10 refreshed + 4 new tests (render_car_wheels_visible,
render_steering_visible, render_suspension_response,
render_wheel_spin_advances). Gates: build clean (-Wall -Wextra
-Werror), render suite 11 tests / 160741 checks, ctest 1/1, Linux
cross-build OK. Visual verification via tools/debug_car_render.c
(kept probe): wheels on ground, steer, suspension response, spin all
correct. Side-finding during verification: PRE-EXISTING ground-quad
near-plane artifact (black wedge / missing triangle when the camera is
inside the +-192 m footprint; also visible in the in-game follow view)
- recorded as D-S3-30 with evidence + follow-up options, NOT fixed here
(touches only the untouched S3a ground path). S3d task-doc box stays
unchecked (car-mesh portion done; debug view + scenery remain).

## Open items (carry-overs, NOT S3b-gating)
1. SDL2d.dll deployment gap: CMake does not copy SDL2d.dll next to
   vrx.exe (it lands in build/_deps/sdl2-build/; manual copy was the
   workaround). A clean build/ fails at launch. Candidate fix:
   POST_BUILD copy in CMakeLists - needs owner nod.
2. patch_context_tool.py (repo root, UNTRACKED): leftover 2026-12-09
   one-shot patch script for Unsloth Studio's llama_cpp.py; unrelated
   to VRX. Disposition asked of owner (timed out); left untouched. Do
   not commit or delete without an answer.
3. tools/check_context.py: llama-server (port 8888) down - re-checked
   2026-12-18 20:15 and again during session 21 (not re-checked
   23:19; assume down). Event-based fallback only.
4. Keyboard injection from agent sessions is environmentally blocked
   (session isolation). Owner runs any keyboard/drive checks - never
   retry injection.
5. Spec-9 PC track editor + binary track export deferred to post-S3
   backlog (D-S3-12); docs/track_format.md section 1 explains. Revisit
   only if the owner wants an editor.
5b. S3b-5 (boundary collision) + S3b-6 (geometry/collision test suite)
   deferred to backlog by owner directive (D-S3-22); revisit before S3
   closes - they remain S3b exit criteria (spec 14 criterion 6).
6. Agent-shell quirk (2026-12-18): zig cc failed with
   "unable to resolve zig cache directory: AppDataDirUnavailable" in
   the isolated shell - prefix with
   `set ZIG_GLOBAL_CACHE_DIR=build\.zig-cache&&` for cross-builds.

## Verification commands (this machine)
- Build:  "C:/Program Files/CMake/bin/cmake.exe" --build build
- Tests:  "C:/Program Files/CMake/bin/ctest.exe" --test-dir build
- Linux cross-build (from repo root; list the .c files explicitly -
  shell may not expand globs into zig; the list has 27 sources and
  includes engine/world/vrx_track_mesh.c; if zig cannot resolve its
  cache, prefix `set ZIG_GLOBAL_CACHE_DIR=build\.zig-cache&&`):
  C:/Users/admin/tools/zig-x86_64-windows-0.17.1/zig.exe cc
  -target x86_64-linux-gnu -std=c99 -Wall -Wextra -Werror
  -Iengine -Ithird_party/small3dlib <engine/core,math,physics,graphics,
  world .c + tests/*.c> -o build/vrx_tests_linux
- Run app: build/vrx.exe (needs SDL2d.dll beside it; Q closes).
Green as of 2026-12-18 23:1x (session 21): build clean
(-Wall -Wextra -Werror), vrx_tests 163146 checks / 0 failures
(suite 10 = 7, suite 11 = 6), ctest 1/1, Linux cross-build OK.

## Next action
No task in progress - session 25 closed the car-viz task and stopped
per PROTOCOL v7. Pending owner inputs / candidate next tasks (owner
picks; do NOT start without a directive):
1. Owner visual check of build/vrx.exe: car wheels/steer/spin (car-viz)
   AND the S3b-7 drivable check (stadium circuit, W/S/A/D, R reset) -
   both are owner-run (keyboard injection blocked).
2. Ground-quad near-plane artifact fix (D-S3-30 follow-ups a..d) -
   needs its own decision pass.
3. S3c order (deferred by the D-S3-25 pull-forward) or backlog
   S3b-5/S3b-6 (D-S3-22).
The old S3b-7 next-action block (stadium table + shape test + commit +
handoff) was COMPLETED in session 24 (commit 2d099ec); its checkpoint
is memory/checkpoints/2026-12-19_2009_S3b7_code_committed.md (written
session 24, committed with the session-25 memory commit).m "0" from D-S3-23 (16 points; cp0 = (0,0,0), cp1 = (0,0,30),
   cp_last = (0,0,-30); corners (0,60)/(−80,60)/(−80,−60)/(0,−60);
   curve points 45 deg steps at (-11.72, 88.28)/(-40, 100)/(-68.28,
   88.28) and mirrored; width 12, bank 0, dry). Rewrite the PROVISIONAL
   comments in track_circuit_v1.h/.c; update the main.c init comment;
   docs/track_format.md section 10 line.
2. tests/test_track.c: add the S3b-7 shape test per D-S3-24 (spawn on
   road, length band, curvature-cross bound) + register it in
   vrx_track_tests[]; refresh the comments that still say
   "provisional ellipse"/"widths vary 10-14 m" (checks themselves stay
   valid unchanged - D-S3-23).
3. Build + ctest green (expected: suite 11 = 7 tests), Linux
   cross-build green, commit "S3b-7: ...".
4. Handoff write scoped to the S3 close-out + backlog pickup
   (S3b-5, S3b-6): CURRENT_STATE next action, checkpoint for S3b-7,
   handoff prompt, commit memory/. Note for the owner: the drivable
   check (build/vrx.exe + keyboard) is still pending - they run it.
Then STOP - do not start S3b-5/6 or S3c in this session.

## Handoff prompt
Read memory/PROTOCOL.md and follow it (task-per-session mode, v7).
memory/ is the authoritative record of this project's progress, not
this conversation.
1. Read memory/CURRENT_STATE.md, the memory/DECISIONS.md index, then
   memory/decisions/s3.md as cited by the task you pick (for car-viz:
   D-S3-25..30; for the ground artifact: D-S3-30; for the S3b-5/6
   backlog: D-S3-22) and the S3c/S3d sections of docs/tasks/S3_pc_renderer.md.
2. Verify reality: git log --oneline -5 (expect 0db3646 = car-viz code
   on top of 2d099ec = S3b-7 code), git status --short (expect only
   ?? patch_context_tool.py), then build + ctest per this file - both
   must be green before any edit.
3. Scope - WAIT FOR AN OWNER DIRECTIVE: session 25 ended with NO
   ACTIVE TASK. Candidates (owner picks): (a) owner visual check of
   build/vrx.exe (car wheels/steer/spin + the S3b-7 drivable check -
   owner-run, keyboard injection blocked, never retry); (b) ground-quad
   near-plane artifact fix (D-S3-30 follow-ups a..d, own decision
   pass); (c) S3c order or backlog S3b-5/S3b-6. Do NOT start any of
   them without the directive. cmake/ctest are not on PATH (use
   "C:\Program Files\CMake\bin\"). Context tool is down (llama-server
   refused) - event-based fallback. zig-cc.bat can hit a cache-rename
   race in the isolated shell; retry the plain compile or call zig.exe
   directly with a repo-local ZIG_GLOBAL_CACHE_DIR.
