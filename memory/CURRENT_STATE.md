# CURRENT_STATE - Project VRX

Last updated: 2026-12-18 22:46 (session 20 - S3b-3 COMPLETE: pure-fx32
road-mesh builder + draw_track on the S3a interface; provisional circuit
renders as one no-cull model with anti-z-fight lift + per-surface
palette; suites 10=7 / 11=4 green; decisions D-S3-17..18; handoff
scoped to S3b-4 only)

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
- S3b-3 DONE (commit f5c0c90, 2026-12-18 session 20): road mesh from
  the runtime format via the S3a interface.
  * engine/world/vrx_track_mesh.h/.c (D-S3-17): pure-fx32 closed-loop
    builder - 2 vertices/segment (left, right edges), banking per format
    section 5 (right = cross(tangent,+Y), up = cross(right,tangent)),
    index formula (2i,2i+1,2j+1)+(2i,2j+1,2j), returns 0 on rejection.
    True geometry only - no lift/colours there.
  * S3a interface widened by ONE field (D-S3-18, recorded): scene
    .draw_track. vrx_render.c reads the v1 singleton read-only, rebuilds
    the mesh every frame while visible (immutable-after-init; no stale
    cache), one static model (max 8192 verts, S3L_Index uint16 fits, no
    chunking, backfaceCulling 0), +64-unit (0.125 m) road lift with the
    ground drawn 64 units lower when the track is on (anti-z-fight),
    per-surface flat palette in the pixel callback (triangleIndex>>1 ->
    segment -> surface). vrx_render now links vrx_core (CMake).
  * main.c: vrx_track_init(circuit_v1) at startup (all platforms),
    scene_from_sim sets draw_track=1, startup print of segment count.
  * Tests: render_track_mesh (suite 10 -> 7; car on segment 0, palette
    pixel count > 500, toggle-off == 0) + track road-mesh build (suite
    11 -> 4; count/indices/separation/banking-sign/rejections).
  * Owner visual check of build/vrx.exe (provisional circuit on screen)
    is OPTIONAL and owner-only; not requested.
- Next item: S3b-4 (per-surface mu groundwork: road vs grass surfaces;
  grass = meaningful grip reduction, spec 14 criterion 5; mu is already
  a tyre-model parameter D-S2c-3 - NO physics retune). Key citations:
  D-S3-14 (windowed nearest-segment detection: on-road |offset| <=
  width/2 -> segment surface_type, off-road -> grass enum 2 until
  shoulder surfaces exist; mu reaches the tyre model via the mu
  argument of vrx_phys_tyre_solve, today VRX_PHYS_MU_DEFAULT at
  engine/core/vrx_sim.c:155) and D-S3-12 (friction table constants).
  Decision pass FIRST (detection API placement, nearest-segment state
  ownership, wiring point), then code.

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
   2026-12-18 20:15, connection refused. Event-based fallback only.
4. Keyboard injection from agent sessions is environmentally blocked
   (session isolation). Owner runs any keyboard/drive checks - never
   retry injection.
5. Spec-9 PC track editor + binary track export deferred to post-S3
   backlog (D-S3-12); docs/track_format.md section 1 explains. Revisit
   only if the owner wants an editor.
6. Agent-shell quirk (2026-12-18): zig cc failed with
   "unable to resolve zig cache directory: AppDataDirUnavailable" in
   the isolated shell - prefix with
   `set ZIG_GLOBAL_CACHE_DIR=build\.zig-cache&&` for cross-builds.

## Verification commands (this machine)
- Build:  "C:/Program Files/CMake/bin/cmake.exe" --build build
- Tests:  "C:/Program Files/CMake/bin/ctest.exe" --test-dir build
- Linux cross-build (from repo root; list the .c files explicitly -
  shell may not expand globs into zig; the list now has 27 sources and
  includes engine/world/vrx_track_mesh.c; if zig cannot resolve its
  cache, prefix `set ZIG_GLOBAL_CACHE_DIR=build\.zig-cache&&`):
  C:/Users/admin/tools/zig-x86_64-windows-0.17.1/zig.exe cc
  -target x86_64-linux-gnu -std=c99 -Wall -Wextra -Werror
  -Iengine -Ithird_party/small3dlib <engine/core,math,physics,graphics,
  world .c + tests/*.c> -o build/vrx_tests_linux
- Run app: build/vrx.exe (needs SDL2d.dll beside it; Q closes).
Green as of 2026-12-18 22:44: build clean (-Wall -Wextra -Werror),
vrx_tests 163122 checks / 0 failures (suite 10 = 7, suite 11 = 4),
ctest 1/1, Linux cross-build OK.

## Next action
S3b-4 ONLY (task-per-session mode, PROTOCOL v7 / D-MEM-6): per-surface
mu groundwork (docs/tasks/S3_pc_renderer.md item S3b-4; spec 14
criterion 5). Shape (settle in a decision pass FIRST, no code):
1. Surface detection per D-S3-14: windowed nearest-segment query around
   the previous frame's segment (~+/-8, widen on failure), lateral
   offset from the centerline; on-road -> segment surface_type, off-road
   -> grass (enum 2) until shoulder surfaces exist. Decide where the
   detection API lives (world vs core), who owns the previous-segment
   state, and how it resets (vrx_sim_reset).
2. Wire friction into the sim: mu argument of vrx_phys_tyre_solve
   (today VRX_PHYS_MU_DEFAULT at engine/core/vrx_sim.c:155) becomes the
   detected surface's vrx_surface_friction value (D-S3-12 constants).
   NO physics retune - mu is a tyre-model parameter (D-S2c-3).
3. Tests: grass reduces grip measurably (spec 14 criterion 5) in the
   existing scenario/physics suites or a new minimal case; detection
   sanity (on-road segment, off-road -> grass, wrap-around segment
   window).
Out of S3b-4 scope: boundary collision + position clamp (S3b-5), full
geometry/collision suite (S3b-6), final Prototype 01 circuit (S3b-7).
Then: build + ctest green, commit as "S3b-4: ...", handoff write scoped
to S3b-5, commit memory/, STOP. Do NOT start S3b-5 or any later item.

## Handoff prompt
Read memory/PROTOCOL.md and follow it (task-per-session mode, v7).
memory/ is the authoritative record of this project's progress, not
this conversation.
1. Read memory/CURRENT_STATE.md, the memory/DECISIONS.md index, then
   memory/decisions/s3.md (D-S3-1..18 - for S3b-4 the load-bearing ones
   are D-S3-12 (friction constants), D-S3-14 (detection + mu wiring
   point), D-S3-16 (singleton API)) and the S3b section of
   docs/tasks/S3_pc_renderer.md (items S3b-4..7; S3b-1..3 done).
2. Verify reality: git log --oneline -5 (expect the S3b-3 memory commit
   on top of f5c0c90 = S3b-3 code, then 2bdf2e6 = S3b-2 memory), git
   status --short (expect only ?? patch_context_tool.py), then build +
   ctest per this file - both must be green before any edit.
3. Scope - EXACTLY ONE task: S3b-4 (per-surface mu groundwork: road vs
   grass surfaces; grass = meaningful grip reduction; mu is already a
   tyre-model parameter - no physics retune). Decision pass first. Do
   NOT start S3b-5 or later even if time remains; after committing
   S3b-4, do the handoff write for S3b-5 and stop. cmake/ctest are not
   on PATH (use "C:\Program Files\CMake\bin\..."). Context tool is down
   (llama-server refused) - event-based fallback. Keyboard injection is
   blocked - never retry; only the owner can run keyboard checks.
