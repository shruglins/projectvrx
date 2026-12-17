# Checkpoint 2026-12-18 00:52 - S3a renderer fix verified + committed; Linux cross-build green

## What happened this session
1. Owner confirmed the present-step renderer fix works ("the fix of the
   renderer in platforms\pc\pc_render.h worked" - the fix actually lives
   in pc_render.c; the .h was untouched).
2. Committed the fix: 8e8b7da "S3a: fix present-step display scrambling
   (D-S3-11) - RGBA32 staging expansion in pc_render_present;
   owner-verified".
3. Recorded D-S3-11 (option B: RGBA32 staging expansion in
   pc_render_present; option A SDL_PIXELFORMAT_RGB24 not taken due to
   untested D3D 24-bit texture risk) in memory/decisions/s3.md;
   DECISIONS.md index updated to D-S3-1..11.
4. Runtime re-check: vrx.exe launched, window "Project VRX (S3a renderer
   foundation)", 10 Hz telemetry, stage timings print
   (render: collect/cull/rasterize/present), no crash. Test instance
   killed afterwards.
5. Keyboard runtime check BLOCKED by environment: synthetic key input
   cannot reach GetAsyncKeyState from this agent session. Verified with
   two independent methods: native keybd_event helper (hold W 3 s ->
   0/60 sightings at 100 ms sampling) and computer_use SendInput
   foreground (0/800 sightings at 10 ms sampling); vrx speed stayed
   0.000 throughout. Session/window-station isolation - NOT a vrx bug
   (keyboard driver unchanged since S2e-a, where it was live-verified:
   "W 4 s -> 20.7 m/s, pos_z +61.9 m"). Owner asked to test manually
   (build\vrx.exe, hold W ~2 s); clarify timed out unanswered.
6. Linux cross-build (S3a exit criterion): zig.exe 0.17.1 called
   directly with -target x86_64-linux-gnu (zig-cc.bat hardcodes the
   Windows target). First attempt found a REAL portability bug:
   tests/test_physics.c used abs() without <stdlib.h> (mingw pulled it
   in transitively; strict musl/C99 does not). Fixed (commit 4998a4a).
   Cross-build then green: ELF x86-64 executable from all vrx_core +
   vrx_render + tests sources, zero warnings under -Wall -Wextra
   -Werror. (Linux binary cannot run on Windows; compile+link is the
   gate, per S2e-a precedent.)
7. Native rebuild after the include: clean; ctest 1/1 green.
8. Task doc docs/tasks/S3_pc_renderer.md: items 1-10 ticked; item 11
   (ROADMAP tick) left open pending the owner keyboard check, with a
   status note.

## Exit-criteria scoreboard (S3a)
- Window opens + scene renders correctly: VERIFIED (owner, D-S3-11).
- Car visibly moves/rotates with keyboard: PENDING owner test (agent
  session cannot inject keys).
- Ground + car flat-shaded, stable frame rate: VERIFIED (telemetry
  ran ~16 min without issue; owner saw the scene).
- Per-stage frame timings print: VERIFIED.
- ctest green (10 suites): VERIFIED (1/1; suite 10 registered).
- Linux cross-build of vrx_core + tests green: VERIFIED (after 4998a4a).
- No change to frozen S2c/S2d physics: VERIFIED (only a test-file
  include changed).

## Open items
1. Owner keyboard test -> then tick task-doc item 11 + ROADMAP S3a.
2. SDL2d.dll deployment gap: CMake does not copy the DLL next to
   vrx.exe (workaround: copy from build/_deps/sdl2-build/). Clean
   build/ dir will fail at launch. Consider POST_BUILD copy (needs
   owner nod; out of S3a scope).
3. patch_context_tool.py (repo root, untracked): leftover 2026-12-09
   one-shot patch script for Unsloth Studio (unrelated to VRX).
   Disposition asked of owner; timed out; left untracked.
4. Context measurement tool down: llama-server (port 8888) refused
   connections, so tools/check_context.py cannot measure; event-based
   fallback in use.