# CURRENT_STATE - Project VRX

Last updated: 2026-12-18 09:55 (session 16 - S3a COMPLETE: owner
confirmed keyboard drive; all 7 exit criteria verified; closed out)

## Where we are
MILESTONE 3, sub-milestone S3a (renderer foundation) is DONE and
closed. Evidence chain:

- S3a core: commit dc03caa (renderer interface + small3dlib core +
  SDL2 present + suite 10 + task/ROADMAP records).
- SEGFAULT fix: D-S3-10, commit dc03caa (triangleCount=72 OOB read in
  drawScene -> bounds guard + completed car triangle table).
- Display-scrambling fix: D-S3-11, commit 8e8b7da (RGBA32 staging
  expansion in pc_render_present; SDL_PIXELFORMAT_RGB888 is an
  XRGB8888 alias = 4 B/px, SDL_pixels.h:253-256, vs 3 B/px upload).
  Owner-verified: scene renders correctly.
- Portability fix: commit 4998a4a (tests/test_physics.c was missing
  <stdlib.h> for abs(); found by the new Linux cross-build).
- Keyboard drive: owner-confirmed 2026-12-18 morning ("yes, car
  accelerates"). Agent session cannot inject synthetic keys (0/60
  keybd_event, 0/800 SendInput @10 ms - session isolation); owner ran
  the test. Driver unchanged since S2e-a (live-verified there).
- All 7 S3a exit criteria verified; task-doc items 1-11 ticked;
  ROADMAP decision-log entry 2026-12-18; checkpoint
  memory/checkpoints/2026-12-18_0955_S3a_complete.md.
- Build clean (-Wall -Wextra -Werror); ctest 1/1 (suite 10
  registered); Linux cross-build green (zig.exe -target
  x86_64-linux-gnu, all 19 sources, zero warnings ->
  build/vrx_tests_linux ELF; compile+link is the gate, S2e-a
  precedent; zig-cc.bat hardcodes the Windows target - call zig.exe
  directly for Linux).
- Frozen S2c/S2d physics untouched. Milestone 2 CLOSED (D-S2e-5).

## Open items (carry-overs, NOT S3a-gating)
1. SDL2d.dll deployment gap: CMake does not copy SDL2d.dll next to
   vrx.exe (it lands in build/_deps/sdl2-build/; manual copy was the
   workaround). A clean build/ fails at launch. Candidate fix:
   POST_BUILD copy in CMakeLists - needs owner nod.
2. patch_context_tool.py (repo root, UNTRACKED): leftover 2026-12-09
   one-shot patch script for Unsloth Studio's llama_cpp.py; unrelated
   to VRX. Disposition asked of owner (timed out); left untouched. Do
   not commit or delete without an answer.
3. tools/check_context.py: llama-server (port 8888) down -> no context
   measurement; event-based fallback only.

## Verification commands (this machine)
- Build:  "C:/Program Files/CMake/bin/cmake.exe" --build build
- Tests:  "C:/Program Files/CMake/bin/ctest.exe" --test-dir build
- Linux cross-build (from repo root; list the 19 .c files explicitly -
  shell may not expand globs into zig; see checkpoint 0955 / task doc):
  C:/Users/admin/tools/zig-x86_64-windows-0.17.1/zig.exe cc
  -target x86_64-linux-gnu -std=c99 -Wall -Wextra -Werror
  -Iengine -Ithird_party/small3dlib <engine/core,math,physics,graphics
  .c + tests/*.c> -o build/vrx_tests_linux
- Run app: build/vrx.exe (needs SDL2d.dll beside it; Q closes).

## Next action
Begin S3b - Track generation (task doc docs/tasks/S3_pc_renderer.md
lines 89-114). DECISION PASS FIRST, before any code (PROTOCOL: settle
DECIDE candidates, record in memory/decisions/s3.md as D-S3-12+):
  (a) track format v1 field set (editable source -> compact runtime);
  (b) spline type (Catmull-Rom vs Bezier) + sampling density;
  (c) collision approach (segment-based vs signed distance).
Then write docs/track_format.md (stub -> real), then code. S3b exit:
closed spline circuit renders + drivable; grass reduces grip in tests;
boundaries contain the car; track tests in ctest; ctest green.

## Handoff prompt
Read memory/PROTOCOL.md, memory/CURRENT_STATE.md, memory/DECISIONS.md
(index), then memory/decisions/s3.md (D-S3-1..11) and
memory/checkpoints/2026-12-18_0955_S3a_complete.md. Verify reality:
git log --oneline -5 (expect the S3a-closure commit on top of
4998a4a, 8e8b7da, 4d45a1b), git status --short (expect only ??
patch_context_tool.py), then cmake --build build && ctest
--test-dir build. S3a is CLOSED - do not reopen it (the SEGFAULT
D-S3-10 and the present-step bug D-S3-11 are both fixed). Resume at
"Next action": the S3b decision pass (track format field set, spline
type, collision approach), recording decisions as D-S3-12+ in
memory/decisions/s3.md. Keyboard injection from this agent session is
environmentally blocked - never retry it; only the owner can run
keyboard checks. cmake/ctest are not on PATH (use "C:\Program Files\
CMake\bin\..."). Context tool is down (llama-server refused) - use
event-based fallback.