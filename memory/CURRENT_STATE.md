# CURRENT_STATE - Project VRX

Last updated: 2026-12-18 21:25 (session 19 - S3b-2 COMPLETE: engine/world
track runtime format + closed Catmull-Rom sampler + provisional circuit +
test suite 11; decision pass D-S3-15..16; build+ctest+cross-build green;
handoff scoped to S3b-3 only)

## Where we are
M3 / S3a (renderer foundation) is CLOSED - do not reopen (checkpoint
memory/checkpoints/2026-12-18_0955_S3a_complete.md). S3b (track
generation) runs in task-per-session mode (PROTOCOL v7 / D-MEM-6): one item
per session, one code commit per item, stop after the handoff write. The 7
items are numbered S3b-1..S3b-7 in docs/tasks/S3_pc_renderer.md.

S3b progress:
- S3b-1 DONE (commit a3cc09c, 2026-12-18): decision pass recorded -
  D-S3-12 track format v1 (two layers: editable control-point C table ->
  in-memory runtime TrackSegment array; spec-9 field set; 'VRXT' header;
  checkpoints = segment indices; surface enum fixed; NO file I/O / no heap
  in v1; editor + binary export deferred to backlog); D-S3-13 uniform
  closed Catmull-Rom, 16 samples/span; D-S3-14 segment-based windowed
  nearest-segment collision (no SDF/grid). docs/track_format.md written
  (stub -> real); task doc S3b-1 ticked. No code (by design).
- S3b-2 DONE (2026-12-18, session 19): engine/world/vrx_track.h/.c -
  runtime format (vrx_track_header 'VRXT'/v1/counts, vrx_track_segment
  spec-9 field set, vrx_track_cp source layer, vrx_surface enum +
  vrx_surface_friction table) + static-singleton generation (vrx_track_
  init/get/segments; D-S3-16, no heap/I/O) + uniform closed Catmull-Rom
  sampler (16 samples/span, D-S3-13). Provisional 16-point ellipse
  circuit engine/world/track_circuit_v1.h/.c (final Prototype 01 circuit
  is S3b-7). tests/test_track.c = suite 11 (generation sanity, triangle
  minimum, input rejection). Decision pass D-S3-15 (field-interpolation
  semantics: width linear fx32, banking integer-lerp turn units wrapping,
  surface piecewise constant per span) + D-S3-16 (static storage, caps
  256 cp / 4096 segments / 8 checkpoints, validation list, one
  checkpoint). docs/track_format.md section 4 updated; task doc ticked.
  Note: fx_vec3_len_sq saturates above ~32768 m^2 - sharp-corner spline
  derivatives need the scale-down pre-shift in vrx_track_normalize_safe.
- Next item: S3b-3 (track rendering: road mesh from the runtime format
  via the S3a interface).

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

## Verification commands (this machine)
- Build:  "C:/Program Files/CMake/bin/cmake.exe" --build build
- Tests:  "C:/Program Files/CMake/bin/ctest.exe" --test-dir build
- Linux cross-build (from repo root; list the .c files explicitly -
  shell may not expand globs into zig; the list now includes
  engine/world/vrx_track.c, engine/world/track_circuit_v1.c and
  tests/test_track.c - verified 2026-12-18 with all 26 sources):
  C:/Users/admin/tools/zig-x86_64-windows-0.17.1/zig.exe cc
  -target x86_64-linux-gnu -std=c99 -Wall -Wextra -Werror
  -Iengine -Ithird_party/small3dlib <engine/core,math,physics,graphics,
  world .c + tests/*.c> -o build/vrx_tests_linux
- Run app: build/vrx.exe (needs SDL2d.dll beside it; Q closes).
Green as of 2026-12-18 21:20: build clean (-Wall -Wextra -Werror),
ctest 1/1 (suite 11 registered), Linux cross-build OK.

## Next action
S3b-3 ONLY (task-per-session mode, PROTOCOL v7 / D-MEM-6): track
rendering - road mesh from the runtime track format via the S3a
renderer interface (docs/tasks/S3_pc_renderer.md item S3b-3; spec
section 9). Suggested shape (decide in a decision pass FIRST per
PROTOCOL v5 if ambiguous):
1. A track-mesh builder in engine/world or engine/graphics: consume the
   runtime segments (vrx_track_get()/vrx_track_segments()) and emit a
   triangle/quad strip mesh (centerline +- width/2, banking applied)
   through the S3a interface (engine/graphics/vrx_render.h - the frozen
   S3a API; do NOT widen it without a recorded decision).
2. Render the provisional circuit (track_circuit_v1) so the S3b-3 slice
   is visible; keep the renderer read-only (it never writes sim state,
   D-S3-3) and fx32/stdint-only in the render path.
3. Tests: extend tests/test_render.c or add a small mesh-builder test;
   keep it minimal - full geometry validation is S3b-6.
Out of S3b-3 scope: per-surface mu wiring (S3b-4), boundary collision +
grip loss (S3b-5), full geometry/collision test suite (S3b-6), the final
Prototype 01 circuit (S3b-7).
Then: build + ctest green, commit as "S3b-3: ...", handoff write scoped
to S3b-4, commit memory/, STOP. Do NOT start S3b-4 or any later item.

## Handoff prompt
Read memory/PROTOCOL.md and follow it (task-per-session mode, v7).
memory/ is the authoritative record of this project's progress, not this
conversation.
1. Read memory/CURRENT_STATE.md, the memory/DECISIONS.md index, then
   memory/decisions/s3.md (D-S3-1..16) and the S3b section of
   docs/tasks/S3_pc_renderer.md (items S3b-3..7; S3b-1..2 done).
   docs/track_format.md is the runtime format S3b-3 renders - read it
   fully, and engine/world/vrx_track.h for the actual structs/API.
2. Verify reality: git log --oneline -5 (expect 5307fae = S3b-2 code on
   top of 2d43fe3 = S3b-1 memory, then a3cc09c = S3b-1 code), git
   status --short (expect only ?? patch_context_tool.py), then build +
   ctest per this file - both must be green before any edit.
3. Scope - EXACTLY ONE task: S3b-3 (track rendering: road mesh from the
   runtime format via the S3a interface). Do NOT start S3b-4 or later
   items even if time remains; after committing S3b-3, do the handoff
   write for S3b-4 and stop. cmake/ctest are not on PATH (use
   "C:\Program Files\CMake\bin\..."). Context tool is down (llama-server
   refused) - event-based fallback. Keyboard injection is blocked - never
   retry; only the owner can run keyboard checks.