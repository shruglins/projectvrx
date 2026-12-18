# CURRENT_STATE - Project VRX

Last updated: 2026-12-18 20:20 (session 18 - S3b-1 COMPLETE: decision pass
D-S3-12..14 + docs/track_format.md written, commit a3cc09c; build+ctest
verified green; handoff scoped to S3b-2 only)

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
- Next item: S3b-2 (spline-based closed circuit generation).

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
  shell may not expand globs into zig; NOTE: S3b-2 adds engine/world
  sources, so this list grows):
  C:/Users/admin/tools/zig-x86_64-windows-0.17.1/zig.exe cc
  -target x86_64-linux-gnu -std=c99 -Wall -Wextra -Werror
  -Iengine -Ithird_party/small3dlib <engine/core,math,physics,graphics
  .c + tests/*.c> -o build/vrx_tests_linux
- Run app: build/vrx.exe (needs SDL2d.dll beside it; Q closes).
Green as of 2026-12-18 20:20: build clean (-Wall -Wextra -Werror),
ctest 1/1 (suite 10 registered).

## Next action
S3b-2 ONLY (task-per-session mode, PROTOCOL v7 / D-MEM-6): spline-based
closed circuit generation (spec section 9). Implement per
docs/track_format.md + D-S3-12..14:
1. engine/world/vrx_track.h/.c: runtime structs (header 'VRXT'/version/
   counts; TrackSegment with the section 3.2 field set), the closed
   Catmull-Rom sampler (16 samples/span, tangent = normalized derivative,
   linear width/banking/surface interpolation) and a generation-init from
   the control-point table. Add engine/world/vrx_track.c to the vrx_core
   source list in CMakeLists.txt (explicit list, lines ~14-21).
2. Provisional control-point table (engine/world/track_circuit_v1.h or
   similar) for generation tests - the final Prototype 01 test circuit is
   S3b-7.
3. Minimal generation sanity checks are welcome in S3b-2 (segment count =
   16*N, loop closure, unit tangents); FULL geometry/collision tests are
   S3b-6 - do not build them out here.
Out of S3b-2 scope: rendering (S3b-3), per-surface mu wiring (S3b-4/5),
boundary collision (S3b-5), the final test circuit (S3b-7).
Then: build + ctest green, commit as "S3b-2: ...", handoff write scoped
to S3b-3, commit memory/, STOP. Do NOT start S3b-3 or any later item.

## Handoff prompt
Read memory/PROTOCOL.md and follow it (task-per-session mode, v7).
memory/ is the authoritative record of this project's progress, not this
conversation.
1. Read memory/CURRENT_STATE.md, the memory/DECISIONS.md index, then
   memory/decisions/s3.md (D-S3-1..14) and the S3b section of
   docs/tasks/S3_pc_renderer.md (items S3b-2..7; S3b-1 done). docs/
   track_format.md is the format S3b-2 implements - read it fully.
2. Verify reality: git log --oneline -5 (expect a3cc09c = S3b-1 on top
   of 34818ff), git status --short (expect only ?? patch_context_tool.py),
   then build + ctest per this file - both must be green before any edit.
3. Scope - EXACTLY ONE task: S3b-2 (spline-based closed circuit generation
   per docs/track_format.md + D-S3-12..14). Do NOT start S3b-3 or later
   items even if time remains; after committing S3b-2, do the handoff
   write for S3b-3 and stop. cmake/ctest are not on PATH (use
   "C:\Program Files\CMake\bin\..."). Context tool is down (llama-server
   refused) - event-based fallback. Keyboard injection is blocked - never
   retry; only the owner can run keyboard checks.