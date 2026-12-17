# CURRENT_STATE - Project VRX

Last updated: 2026-12-17 23:49 (session 15 - memory housekeeping only;
no project code changed by session 15)

## Where we are
S3a implementation COMPLETE and committed (dc03caa; memory 2f52cc8).
Build clean (-Wall -Wextra -Werror); vrx_tests exit 0; ctest 1/1;
suite 10 green (6 tests / 19 checks).

Session 14 = S3a verification pass, STOPPED at the runtime check per
the user constraint ("if there's any issue when running vrx.exe,
stop"):
- Checklist reconciliation: all 11 task-doc items verified against
  code/build (items 1-10 confirmed; item 11 ROADMAP tick is part of
  the final step).
- Runtime check found a PRESENT-STEP BUG (root-caused, NOT fixed by
  session 14):
  - Launch 1 failed: SDL2d.dll not found next to the exe (SDL_SHARED
    puts it in build/_deps/sdl2-build/). Copied manually to build/
    next to vrx.exe - a DEPLOYMENT GAP (CMake does not copy it;
    consider a POST_BUILD copy later).
  - Launch 2 (with DLL deployed): process stable, window "Project VRX
    (S3a renderer foundation)" opens, 10 Hz telemetry OK, stage
    timings print (render: collect/cull/rasterize/present).
  - BUG: displayed scene is scrambled - ground shows a repeating
    (0,90,0)/(0,0,90)/(90,0,0) stripe pattern (period 6 px after the
    2x blit) instead of solid green; car smeared into channel-
    rotated colors. ROOT CAUSE: pc_render.c creates the streaming
    texture with SDL_PIXELFORMAT_RGB888, which in SDL2 is an alias
    for XRGB8888 = 4 bytes/pixel (SDL_pixels.h:253-256), while we
    upload 3-byte/pixel data (pitch 640*3). SDL consumes 2560 bytes
    per texture row from a 1920-byte source row = 3->4 byte packing
    mismatch. Observed pattern matches the byte-level analysis
    exactly. Framebuffer/renderer are CORRECT (ctest green); the bug
    is solely in the present step.
  - Fix options (user decides):
    A) One-line: SDL_PIXELFORMAT_RGB24 (ARRAYU8, RGB array order,
       24 bits, 3 bytes - SDL_pixels.h:247-249; exact match to our
       byte layout). RISK: the accelerated D3D backend makes no
       explicit mention of 24-bit support - needs an empirical test;
       fallback = B.
    B) Expand to RGBA in pc_render_present (static 640*480*4 scratch,
       ~10 lines), texture format RGBA32/ABGR32. No driver risk;
       small extra cost inside present_ms.
- Keyboard test NOT performed (stopped at the bug). Linux
  cross-build not started. ROADMAP tick not done.
- vrx.exe (pid 26656 at the time) was LEFT RUNNING with the scrambled
  window so the user can inspect it; close with Q or taskkill.
- TREE NOTE (session 15, 2026-12-17 23:49): platforms/pc/pc_render.c
  carries UNCOMMITTED changes matching present-fix option B (RGBA32
  staging expansion in pc_render_present; code comment cites D-S3-11,
  which is NOT in the decisions log yet). Not verified (no build/run
  in session 15). Do NOT discard or commit it silently - confirm with
  the owner which fix was chosen, then verify and record D-S3-11.
- MEMORY SPLIT (session 15, D-MEM-5, PROTOCOL v6): DECISIONS.md is now
  an INDEX; entries live in memory/decisions/{meta,s2b,s2c,s2d,s2e,
  s3}.md (moved verbatim, IDs unchanged). Read decisions from the
  per-milestone files only; new decisions append to decisions/s3.md
  until S3 closes. Older checkpoints reference the pre-split
  DECISIONS.md paths - resolve their D-ids via the DECISIONS.md index.

## Active task / Next action
Present-step fix: the tree now carries an UNCOMMITTED option-B
candidate (see TREE NOTE). Next action:
0. Confirm with the owner that option B was chosen and the change is
   to be kept; record D-S3-11 in memory/decisions/s3.md.
1. Rebuild; run vrx.exe; verify the scene visually (expect: black sky,
   solid green ground, red car; verify with the pixel-classification
   method - renderer contract: clear black, car (200,0,0), ground
   (0,90,0)).
2. Finish the runtime check: keyboard (W accelerates - telemetry
   speed/pos change; A/D steer), stage timings confirmed printing.
3. Linux cross-build of vrx_core + tests (zig cc; vrx_core stays
   SDL-free; pc_render.c/_WIN32 guard keeps Linux headless).
4. Tick the task-doc boxes, mark ROADMAP S3a, checkpoint, commit
   memory.
Exit (S3a): window opens; car visibly moves/rotates with keyboard
input; stage timings print; ctest green (10 suites); Linux
cross-build of vrx_core + tests still green; frozen S2c/S2d physics
untouched. Bounded reads: this file + docs/tasks/S3_pc_renderer.md +
memory/decisions/s3.md D-S3-1..10. Do not reopen S2 scope; do not
retune S2c/S2d (frozen, validated, green).

## Backlog (carried; not S3-gating)
- SDL2d.dll deployment: CMake POST_BUILD copy next to vrx.exe (the
  manual copy in build/ is session-local; a clean build dir loses it).
- Steering rack: rate-limited rack (D-S2d-7); full D-S2d-9 test
  battery.
- Balance-retune candidate - ONLY if a later milestone wants stronger
  tuning (measured K near-neutral, D-S2e-3; handling numbers + slide
  recipes pinned in test_scenarios.c and the decisions log
  (D-S2e-3/D-S2c-6/D-S2d-1) - do not re-derive).
- Runtime setup parameters (post-S3).
- Housekeeping (optional): curate durable decisions/ items into the
  ROADMAP decision log (milestone end, separate edit).
S3-scoped items now live in the task doc: spec-14 debug view -> S3d
(D-S2e-4); track format + per-surface mu -> S3b; full chase camera +
HUD + lap timing -> S3c.

## Verification commands (from repo root)
- "C:\Program Files\CMake\bin\cmake.exe" --build build
- "C:\Program Files\CMake\bin\ctest.exe" --test-dir build
  (expect 1/1 PASS, exit 0; cumulative ~76 tests / 160727 checks /
  0 failures - render suite adds 6 tests / 19 checks on the 70-test /
  160708-check baseline)
- git log --oneline -3 / git status --short (expect: pc_render.c
  modified-uncommitted = the option-B candidate fix; patch_context_
  tool.py untracked - an Unsloth Studio llama-server helper, NOT
  project code; leave untracked)

## Key facts learned (don't re-derive)
- SDL2 texture-format trap (session 14): SDL_PIXELFORMAT_RGB888 is an
  ALIAS FOR XRGB8888 - PACKED32, 4 bytes/pixel, despite the 24-bit-
  sounding name. Uploading 24-bit data (pitch W*3) to such a texture
  scrambles the image as a 3->4 byte packing mismatch (period-6
  GG/BB/RR stripes after a 2x blit). True 24-bit format:
  SDL_PIXELFORMAT_RGB24 (ARRAYU8, RGB array order, 24 bits, 3 bytes).
  RULE: texture format bytes/pixel * width must equal the upload
  pitch before SDL_UpdateTexture.
- SDL_SHARED=ON puts SDL2d.dll in build/_deps/sdl2-build/, NOT next
  to the exe -> launch fails with "cannot open shared object file".
  Manual copy next to vrx.exe works; clean build dir loses it (see
  backlog POST_BUILD item).
- Visual verification without a vision model (this env has none):
  classify framebuffer pixels with Python/PIL (renderer contract:
  black clear, car (200,0,0), ground (0,90,0)); a spatial ASCII map +
  raw pixel dump localized the packing bug. A uniform region turning
  into a period-N stripe pattern always means a packing/stride
  mismatch, never a capture or color issue.
- small3dlib count semantics (D-S3-10): S3L_model3DInit takes VERTEX
  and TRIANGLE counts and multiplies by 3 internally; passing component
  counts = OOB index reads = SIGSEGV on the first drawScene.
- small3dlib (grounded 2026-12-16, README fetched): CC0 1.0 + patent/
  trademark waiver; single header; pure C99; ONLY 32-bit integer math
  (S3L_Unit, S3L_FRACTIONS_PER_UNIT scale), no float by default; deps =
  stdint only, no stdio, no heap; pixels via user S3L_PIXEL_FUNCTION
  callback (define before include); z-buffer or triangle-sort modes;
  near-plane clip strategies; top-left rule. Escape hatches:
  S3L_USE_WIDER_TYPES (fixes integer camera jerk), S3L_MAX_TRIANGLES_
  DRAWN (sort-mode triangle cap). No subpixel accuracy (PS1-style -
  acceptable for the flat-shaded target). Windows IS listed among
  tested platforms. PC examples use SDL (programs/level.c).
- Probe-verified small3dlib facts (session 11, zig cc): config macros
  S3L_RESOLUTION_X/Y, S3L_Z_BUFFER, S3L_FLAT (forces
  S3L_PERSPECTIVE_CORRECTION 0), S3L_PIXEL_FUNCTION (fn + args defined
  BEFORE include); U = S3L_F = 512 = 1 library unit ("like 1 meter");
  angles full circle = 512 units; left-handed +X right +Y up +Z fwd =
  EXACT match to docs/coordinate_system.md; camera unrotated looks
  along +z; S3L_Model3D.transform gives per-model world transform
  (no per-vertex CPU work needed for a moving car); S3L_drawScene is
  the ONLY public draw entry - transform/project/cull/rasterize are
  fused inside it (stage-timing consequence: our explicit stages are
  collect / model-cull / drawScene / present); default
  backfaceCulling = 2 (CCW culled) - ground planes need winding
  flipped or per-model culling off; ground quad must start in front
  of the camera (quad straddling the camera position fails near-clip)
  - AMENDED: with S3L_NEAR_CROSS_STRATEGY 2 (the S3a config) the quad
  may straddle the camera: the follow cam sits inside the +-98304-unit
  ground and renders green in ctest; S3L_USE_WIDER_TYPES 0 =>
  S3L_ScreenCoord is int16 (screen-coord wrap class of bugs; the
  rasterizer clips x to [0,RES_X] and guards y >= 0, and the pixel
  callback now bounds-checks defensively). Header is single-TU by
  design (include once, in vrx_render.c).
- Renderer contract: reads sim state, never writes; vrx_sim_step stays
  a pure function of (state, input); frozen S2c/S2d physics untouched.
- Steering is PASS-THROUGH (vrx_sim.c:96,138; rack deferred) - steer
  values stay <= ~1024 tu (D-S2c-6 validated range).
- Slip angle / tyre forces / normal loads are per-step LOCALS in
  vrx_sim_step (D-S2b-7a), not state fields - the S3d debug view needs
  additive plumbing for these.
- Handling balance + slide recipes: pinned in test_scenarios.c and
  the decisions log (D-S2e-3, D-S2c-6, D-S2d-1) - do not re-derive or
  retune.
- Probe build line (throwaway probes): "C:/Users/admin/tools/
  vrx-toolchain/zig-cc.bat" -Iengine <probe> engine/core/*.c
  engine/math/*.c engine/physics/*.c -o build/x.exe (zig-cc not on
  PATH; -fsyntax-only cross-compiles fail - compile .o). NOTE:
  zig-cc.bat hardcodes -target x86_64-windows-gnu; a Linux cross-build
  must call zig.exe directly with a Linux target.
- Test helpers (speed_mps/gear_of/turn_signed/mkfx) are file-local
  statics; test_scenarios.c has its own copies (self-contained style).
- Test-suite registration: extern const vrx_test_case vrx_X_tests[] +
  vrx_X_count in test_main.c + source in the vrx_tests list in
  CMakeLists.txt.
- Debugger state (D-S3-10): LLVM lldb BROKEN here (missing
  python311.dll; machine python = 3.14); no gdb; winpty unusable in
  non-tty shells. Crash-localization without a debugger:
  setvbuf(stdout, NULL, _IONBF, 0) at main() start - the last [RUN]
  line survives a SIGSEGV. If a live backtrace is ever needed: install
  MSYS2 + mingw-w64 gdb, or Python 3.11 x64 to repair lldb.

## Tooling (meta)
- Context detection: `python tools/check_context.py` - BROKEN since
  2026-12-17: local llama-server (127.0.0.1:8888) down (connection
  refused). Fall back to event-based threshold management per
  PROTOCOL.md v4 (soft 65% / hard 80% on code edits). ContextLimit=
  124160 when the counter works.
- No vision model in this environment (vision_analyze errors: model
  server "started without a vision encoder"); verify rendered output
  programmatically (PIL pixel classification, see key facts).
- web_extract is broken in this environment - fetch external docs with
  curl to an ABSOLUTE scratch path ($TMPDIR does not persist between
  terminal calls).

## Handoff prompt (paste this to resume)
Read memory/PROTOCOL.md and follow it. memory/ is the authoritative record
of this project's progress, not this conversation.
1. Read memory/CURRENT_STATE.md, then the memory/DECISIONS.md index +
   only the decisions/ file(s) the task cites.
2. Verify the recorded state against reality (git status + the
   verification commands in CURRENT_STATE.md). Reconcile memory first
   if it differs.
3. Resume from the recorded "Next action": the present-step display bug
   (SDL_PIXELFORMAT_RGB888 = XRGB8888 vs our 24-bit upload in
   pc_render.c) is root-caused (CURRENT_STATE "Where we are"), and the
   tree carries an UNCOMMITTED option-B candidate fix in
   platforms/pc/pc_render.c (RGBA32 staging; cites D-S3-11, which is
   NOT in the log yet). Confirm with the owner that B was chosen and
   the change kept; then rebuild, run vrx.exe, pixel-classification
   check, record D-S3-11 in memory/decisions/s3.md, and finish the
   runtime checklist (keyboard, timings, ROADMAP tick, Linux
   cross-build). Renderer implementation is committed (dc03caa) and
   ctest is green - do NOT re-fix the SEGFAULT (D-S3-10). Milestone 2
   is CLOSED (D-S2e-5). Bounded reads: this file + the task doc +
   memory/decisions/s3.md D-S3-1..10.
Current task: S3a verification pass - tree carries an uncommitted
option-B present-step fix (cites D-S3-11); confirm with owner, verify,
record, finish checklist.