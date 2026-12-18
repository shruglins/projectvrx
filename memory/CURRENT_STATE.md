# CURRENT_STATE - Project VRX

Last updated: 2026-12-18 23:55 (session 23 - S3b-7 IN PROGRESS:
decision pass recorded as D-S3-23..24 (stadium "0" circuit, spawn-on-road
placement, owner-run drivable check + pinned suite-11 invariants); code
next. S3b-5/6 stay deferred to backlog (D-S3-22).)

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
- Remaining S3b-7 steps: write the table + comment updates (header/.c,
  main.c, docs/track_format.md section 10) + the new suite-11 test;
  build + ctest + Linux cross-build green; commit "S3b-7: ..."; then
  the handoff write for the S3 close-out + backlog pickup and STOP.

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
S3b-7 ONLY (task-per-session mode, PROTOCOL v7 / D-MEM-6) - decision
pass DONE (D-S3-23..24 in memory/decisions/s3.md), now the code:
1. Replace the table in engine/world/track_circuit_v1.c with the
   stadium "0" from D-S3-23 (16 points; cp0 = (0,0,0), cp1 = (0,0,30),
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
   memory/decisions/s3.md (D-S3-1..22 - for S3b-7 the load-bearing ones
   are D-S3-12..16 (format + spline + provisional circuit), D-S3-17/18
   (mesh/render path), D-S3-19..21 (detection + mu wiring + test home),
   D-S3-22 (owner directive: S3b-5/6 deferred, S3b-7 next)) and the S3b
   section of docs/tasks/S3_pc_renderer.md (items S3b-5..7; S3b-1..4
   done, S3b-5/6 deferred).
2. Verify reality: git log --oneline -5 (expect d81072f = S3b-4 memory
   commit on top of 23edc7a = S3b-4 code, then 5afa13e = S3b-3 memory,
   plus the session-22 plan-change memory commit), git status --short
   (expect only ?? patch_context_tool.py), then build + ctest per this
   file - both must be green before any edit.
3. Scope - EXACTLY ONE task: S3b-7 (Prototype 01 test circuit + owner
   drivable check; spec section 14). Decision pass first. S3b-5 (boundary
   collision) and S3b-6 (collision tests) are DEFERRED to backlog (D-S3-22)
   - do NOT implement them here. After committing S3b-7, do the handoff
   write for the S3 close-out + backlog pickup and stop. cmake/ctest are
   not on PATH (use "C:\Program Files\CMake\bin\..."). Context tool is
   down (llama-server refused) - event-based fallback. Keyboard injection
   is blocked - never retry; only the owner can run the drivable check.
