# CURRENT_STATE - Project VRX

Last updated: 2026-12-18 20:05 (session 17 - task-per-session mode adopted
for S3b: PROTOCOL v7 + D-MEM-6; build+ctest verified green; handoff scoped
to S3b-1 only)

## Where we are
M3 / S3a (renderer foundation) is CLOSED - all 7 exit criteria verified,
owner-confirmed (checkpoint memory/checkpoints/2026-12-18_0955_S3a_complete.md;
task-doc item 11; ROADMAP decision-log entry 2026-12-18). Do not reopen S3a.

Next work is S3b (track generation), now run in task-per-session mode
(PROTOCOL v7 / D-MEM-6): one task item per session, one code commit per
item, stop after the handoff write. The 7 items are numbered S3b-1..S3b-7
in docs/tasks/S3_pc_renderer.md ("S3b" section).

S3b progress: NOT STARTED. S3b-1 = the decision pass (record D-S3-12+ in
memory/decisions/s3.md) + write docs/track_format.md (stub today).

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
   2026-12-18 20:05, connection refused. Event-based fallback only.
4. Keyboard injection from agent sessions is environmentally blocked
   (session isolation; 0/800 SendInput sightings during S3a). Owner runs
   any keyboard/drive checks - never retry injection.

## Verification commands (this machine)
- Build:  "C:/Program Files/CMake/bin/cmake.exe" --build build
- Tests:  "C:/Program Files/CMake/bin/ctest.exe" --test-dir build
- Linux cross-build (from repo root; list the 19 .c files explicitly -
  shell may not expand globs into zig):
  C:/Users/admin/tools/zig-x86_64-windows-0.17.1/zig.exe cc
  -target x86_64-linux-gnu -std=c99 -Wall -Wextra -Werror
  -Iengine -Ithird_party/small3dlib <engine/core,math,physics,graphics
  .c + tests/*.c> -o build/vrx_tests_linux
- Run app: build/vrx.exe (needs SDL2d.dll beside it; Q closes).
Green as of 2026-12-18 20:05: build clean (-Wall -Wextra -Werror),
ctest 1/1 (suite 10 registered).

## Next action
S3b-1 ONLY (task-per-session mode, PROTOCOL v7 / D-MEM-6). This session:
1. Decision pass, no code: settle + record in memory/decisions/s3.md as
   D-S3-12+: (a) track format v1 field set (editable source -> compact
   runtime); (b) spline type (Catmull-Rom vs Bezier) + sampling density;
   (c) collision approach (segment-based vs signed distance).
2. Write docs/track_format.md (stub -> real) from the decided fields.
3. Verify build + ctest green, commit as "S3b-1: ...", then the handoff
   write scoped to S3b-2 (spline circuit generation), commit memory/,
   STOP. Do NOT start S3b-2 or any later item.

## Handoff prompt
Read memory/PROTOCOL.md and follow it (task-per-session mode, v7).
memory/ is the authoritative record of this project's progress, not this
conversation.
1. Read memory/CURRENT_STATE.md, the memory/DECISIONS.md index, then
   memory/decisions/s3.md (D-S3-1..11) and the S3b section of
   docs/tasks/S3_pc_renderer.md (items S3b-1..7).
2. Verify reality: git log --oneline -5 (expect the S3b-1 commits on top
   of e4cf54f = the v7 setup commit, then 4e76e37 = S3a closure), git
   status --short (expect only ?? patch_context_tool.py), then build +
   ctest per this file - both must be green before any edit.
3. Scope - EXACTLY ONE task: S3b-1 (decision pass D-S3-12+ then
   docs/track_format.md). Do NOT start S3b-2 or later items even if time
   remains; after committing S3b-1, do the handoff write for S3b-2 and
   stop. cmake/ctest are not on PATH (use "C:\Program Files\CMake\bin\
   ..."). Context tool is down (llama-server refused) - event-based
   fallback. Keyboard injection is blocked - never retry; only the owner
   can run keyboard checks.