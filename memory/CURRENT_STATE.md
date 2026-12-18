# CURRENT_STATE - Project VRX

Last updated: 2026-12-18 23:19 (session 21 - S3b-4 COMPLETE: stateless
windowed surface detection in engine/world + per-surface mu at the sim
tyre-solve call; brake-to-stop grip comparison pinned (road 5.96 m vs
grass 11.09 m, ratio 1.86); suites 10=7 / 11=6 green; decisions
D-S3-19..21; handoff scoped to S3b-5 only)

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
- Next item: S3b-5 (track boundary collision: the car cannot drive off
  indefinitely - spec 14 criterion 6). Surface detection + mu feeding
  are DONE (S3b-4), so S3b-5 is purely the containment mechanism.
  Decision pass FIRST (no code): clamp mechanism (position clamp vs
  wall impulse vs steering-only warning), interaction with the frozen
  suspension/ground-plane solve and the brake-hold ordering, what mu
  does during/after a clamp, reset semantics, and the test shape.
  Cite D-S3-14 (detection feeds the sim), D-S3-19/20 (the detection +
  wiring that exists now), D-S2c-1 (world-vertical loads), D-S2d-5/6
  (brake hold ordering in vrx_sim_step).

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
S3b-5 ONLY (task-per-session mode, PROTOCOL v7 / D-MEM-6): track
boundary collision (docs/tasks/S3_pc_renderer.md item S3b-5; spec 14
criterion 6 - "the car cannot drive off indefinitely"). Shape (settle
in a decision pass FIRST, no code):
1. Containment mechanism DECIDE candidates: lateral position clamp to
   a track-relative limit vs impulse/wall force vs soft penalty force.
   Constraints to respect: the frozen S2c/S2d physics functions are
   untouchable (containment lives in vrx_sim_step / a new engine
   layer, like the mu wiring); D-S2c-1 world-vertical suspension
   loads; the brake-hold phase ordering inside vrx_sim_step (D-S2d-5/6
   comment block); vrx_sim_step stays a function of (state, input)
   (D-S3-20 purity note).
2. Reuse the S3b-4 detection result: vrx_track_hit already carries
   segment + lateral_offset; the hit is computed every step in
   vrx_sim_step - decide whether the clamp reads it directly (no
   second query) and what mu does at/after the boundary (grass mu
   already applies off-road).
3. Tests (suite 11 per D-S3-21 precedent, or a decision-pass-chosen
   home): the car driven off-road cannot pass the boundary (measured
   + pinned limit), on-road driving unaffected (regression band),
   determinism (same input -> same state), saturation check.
Out of S3b-5 scope: full geometry/collision suite (S3b-6), final
Prototype 01 circuit + owner drivable check (S3b-7). Then: build +
ctest green, Linux cross-build green, commit as "S3b-5: ...", handoff
write scoped to S3b-6, commit memory/, STOP. Do NOT start S3b-6 or any
later item.

## Handoff prompt
Read memory/PROTOCOL.md and follow it (task-per-session mode, v7).
memory/ is the authoritative record of this project's progress, not
this conversation.
1. Read memory/CURRENT_STATE.md, the memory/DECISIONS.md index, then
   memory/decisions/s3.md (D-S3-1..21 - for S3b-5 the load-bearing ones
   are D-S3-14 (detection spec), D-S3-19 (vrx_track_detect API + hit
   fields), D-S3-20 (sim wiring + purity note + reset semantics),
   D-S2c-1 and D-S2d-5/6 in memory/decisions/s2c.md / s2d.md (step
   ordering the clamp must respect)) and the S3b section of
   docs/tasks/S3_pc_renderer.md (items S3b-5..7; S3b-1..4 done).
2. Verify reality: git log --oneline -5 (expect the S3b-4 memory commit
   on top of 23edc7a = S3b-4 code, then 5afa13e = S3b-3 memory), git
   status --short (expect only ?? patch_context_tool.py), then build +
   ctest per this file - both must be green before any edit.
3. Scope - EXACTLY ONE task: S3b-5 (track boundary collision: the car
   cannot drive off indefinitely; spec 14 criterion 6; surface
   detection + mu wiring already done in S3b-4 - this is purely the
   containment mechanism). Decision pass first. Do NOT start S3b-6 or
   later even if time remains; after committing S3b-5, do the handoff
   write for S3b-6 and stop. cmake/ctest are not on PATH (use "C:\Program
   Files\CMake\bin\..."). Context tool is down (llama-server refused)
   - event-based fallback. Keyboard injection is blocked - never retry;
   only the owner can run keyboard checks.
