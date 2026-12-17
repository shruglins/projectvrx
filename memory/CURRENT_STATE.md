# CURRENT_STATE - Project VRX

Last updated: 2026-12-18 00:52 (session 16 - S3a renderer fix verified
+ committed; Linux cross-build green; keyboard check pending owner)

## Where we are
S3a is one owner-test away from complete. The present-step display
scrambling (session 14 root-cause) is FIXED, committed and
owner-verified:

- Commit 8e8b7da "S3a: fix present-step display scrambling (D-S3-11) -
  RGBA32 staging expansion in pc_render_present; owner-verified".
  Fix = option B: static RGBA32 staging buffer + RGB->RGBA expansion
  loop in pc_render_present; texture format SDL_PIXELFORMAT_RGBA32.
  (Owner said "pc_render.h"; the fix lives in pc_render.c - the .h was
  never modified.) D-S3-11 recorded in memory/decisions/s3.md;
  DECISIONS.md index = D-S3-1..11.
- Commit 4998a4a "tests: include stdlib.h for abs() - found by S3a
  Linux cross-build (strict musl/C99)". tests/test_physics.c used
  abs() without <stdlib.h>; mingw pulled it in transitively. Test-file
  only; frozen S2c/S2d physics untouched.
- Build clean (-Wall -Wextra -Werror); ctest 1/1; suite 10 green.
- Linux cross-build GREEN: zig.exe -target x86_64-linux-gnu over all
  vrx_core + vrx_render + tests sources -> build/vrx_tests_linux
  (ELF x86-64, zero warnings). Compile+link is the gate (a Linux
  binary can't run on Windows; S2e-a precedent). NOTE: zig-cc.bat
  hardcodes the Windows target - call zig.exe directly for Linux.
- Task doc docs/tasks/S3_pc_renderer.md items 1-10 TICKED; item 11
  (ROADMAP tick) open pending the keyboard check (status note in doc).

## S3a exit-criteria scoreboard
- Window opens + scene renders: VERIFIED (owner).
- Car visibly moves/rotates with keyboard: PENDING - agent session
  cannot inject keys (see Blocked). Driver code unchanged since
  S2e-a, where it was live-verified ("W 4 s -> 20.7 m/s").
- Flat-shaded ground+car, stable frame rate: VERIFIED (telemetry ran
  ~16 min clean; owner saw the scene).
- Per-stage timings print: VERIFIED ("render: collect/cull/rasterize/
  present").
- ctest green (10 suites): VERIFIED.
- Linux cross-build green: VERIFIED (after 4998a4a).
- Frozen physics unchanged: VERIFIED.

## Blocked
- KEYBOARD TEST: synthetic input cannot reach GetAsyncKeyState from
  this agent session. Proven with two methods: native keybd_event
  helper (hold W 3 s -> 0/60 sightings) and computer_use SendInput
  foreground (0/800 at 10 ms sampling); vrx speed stayed 0.000.
  Session/window-station isolation - NOT a vrx bug. Owner asked to run
  build\vrx.exe and hold W ~2 s (clarify sent ~00:45, timed out).
  DO NOT burn more probe budget on injection; it is environmental.
- tools/check_context.py: llama-server (port 8888) down -> no context
  measurement; event-based fallback only.

## Open items (in order)
1. Owner keyboard confirmation -> tick task-doc item 11 + ROADMAP S3a
   -> S3a COMPLETE -> start S3b per task doc.
2. SDL2d.dll deployment gap: CMake does not copy SDL2d.dll next to
   vrx.exe (it lands in build/_deps/sdl2-build/; manual copy was the
   workaround). A clean build/ fails at launch. Candidate fix:
   POST_BUILD copy in CMakeLists - needs owner nod (out of S3a scope).
3. patch_context_tool.py (repo root, UNTRACKED): leftover 2026-12-09
   one-shot patch script for Unsloth Studio's llama_cpp.py (adds
   get_context_status tool); unrelated to VRX. Disposition asked of
   owner (timed out); left untouched. Do not commit or delete without
   an answer.
4. vrx.exe test instance killed (taskkill); no stray processes.

## Verification commands (this machine)
- Build:  "C:/Program Files/CMake/bin/cmake.exe" --build build
- Tests:  "C:/Program Files/CMake/bin/ctest.exe" --test-dir build
- Linux cross-build (from repo root, all sources on one line):
  C:/Users/admin/tools/zig-x86_64-windows-0.17.1/zig.exe cc
  -target x86_64-linux-gnu -std=c99 -Wall -Wextra -Werror
  -Iengine -Ithird_party/small3dlib engine/core/*.c engine/math/*.c
  engine/physics/*.c engine/graphics/vrx_render.c tests/*.c
  -o build/vrx_tests_linux   (shell may not expand globs into zig;
  list the 19 .c files explicitly if needed - see checkpoint 0052)
- Run app: build/vrx.exe (needs SDL2d.dll beside it; Q closes).

## Next action
Ask the owner: "Did you test the keyboard - hold W in vrx.exe, does
the car accelerate?" If YES: tick task-doc item 11 + ROADMAP S3a
section (### S3 line stays [ ] until S3 exit; add a decision-log line
"S3a done 2026-12-XX"), write the S3a-complete checkpoint, commit
memory/, then begin S3b (task doc docs/tasks/S3_pc_renderer.md, S3b
section). If NO/issue: stop and root-cause per the stop-rule.

## Handoff prompt
Read memory/PROTOCOL.md, memory/CURRENT_STATE.md, memory/DECISIONS.md
(index), then memory/decisions/s3.md (D-S3-1..11) and
memory/checkpoints/2026-12-18_0052_S3a_renderer_fix_verified.md.
Verify reality: git log --oneline -4 (expect 4998a4a, 8e8b7da,
4d45a1b), git status --short (expect only ?? patch_context_tool.py +
memory edits), then cmake --build build && ctest --test-dir build.
Resume at "Next action". Milestone 2 CLOSED (D-S2e-5) - do not reopen.
Do NOT re-fix the SEGFAULT (D-S3-10, dc03caa) or the present-step bug
(D-S3-11, 8e8b7da) - both closed. Keyboard injection from this agent
session is environmentally blocked (0/800 sightings, two methods);
do not retry it - only the owner can run the keyboard test. cmake/ctest
are not on PATH (use "C:\Program Files\CMake\bin\..."). Context tool
is down (llama-server refused) - use event-based fallback.