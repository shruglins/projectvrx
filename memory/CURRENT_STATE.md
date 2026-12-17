# CURRENT_STATE - Project VRX

Last updated: 2026-12-17 20:55 (session 13)

## Where we are
S3a implementation COMPLETE and committed (dc03caa, 2026-12-17). The
dead session's S3a work (renderer core, SDL2 present layer, suite 10,
CMake wiring) was inherited uncommitted with vrx_tests SEGFAULT; this
session root-caused and fixed it (DECISIONS.md D-S3-10) and committed
the whole verified state. Build clean (-Wall -Wextra -Werror);
vrx_tests exit 0; ctest 1/1 PASS. Suite 10 (tests/test_render.c):
6 tests / 19 checks, all green (follow-camera smoke, yaw sign,
behind-camera cull, ground toggle, stage timings, resize no-op + null
clock). Remaining: the S3a verification pass (next action) - reconcile
the task-doc checklist against reality, runtime window check, ROADMAP
tick, checkpoint. The task-doc checkboxes are still unticked; do not
treat the items as pending work until that pass says so.

## Active task / Next action
S3a verification pass (user constraint: one task at a time, stop when
each is completed):
1. Reconcile the 11 S3a checklist items (task doc lines 35-68) against
   reality. Implemented per code inspection: 1 probe, 2 vendor, 3 CMake
   SDL2, 4 vrx_render interface, 5 pc_render SDL2 glue, 6 test_render
   suite 10, 8 placeholder mesh, 9 main.c render hook, 10 Windows
   guard (_WIN32). Verify 7 (per-stage timing: vrx_render_timings has
   collect/cull/rasterize/present_ms - confirm the PC exe prints/uses
   them) and 10's Linux side (vrx_core SDL-free; _WIN32 guards on
   pc_render only).
2. Runtime check: run build/vrx.exe - window opens, car visibly
   moves/rotates with keyboard input, stage timings appear (task-doc
   S3a exit criteria). Opens a visible window - coordinate with user.
3. Linux cross-build of vrx_core + tests still green (zig cc can
   cross-compile; never run by any session so far).
4. Tick the task-doc boxes, mark ROADMAP S3a, write checkpoint,
   commit memory.
Exit (S3a): window opens; car visibly moves/rotates with keyboard
input; stage timings print; ctest green (10 suites); Linux cross-build
of vrx_core + tests still green; frozen S2c/S2d physics untouched.
Bounded reads: this file + docs/tasks/S3_pc_renderer.md + DECISIONS.md
D-S3-1..10. Do not reopen S2 scope; do not retune S2c/S2d (frozen,
validated, green).

## Backlog (carried; not S3-gating)
- Steering rack: rate-limited rack (D-S2d-7); full D-S2d-9 test battery.
- Balance-retune candidate - ONLY if a later milestone wants stronger
  tuning (measured K near-neutral, D-S2e-3; handling numbers + slide
  recipes pinned in test_scenarios.c and DECISIONS.md D-S2e-3/D-S2c-6/
  D-S2d-1 - do not re-derive).
- Runtime setup parameters (post-S3).
- Housekeeping (optional): curate durable DECISIONS.md items into the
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
- git log --oneline -3 / git status --short (expect clean except the
  intentionally-untracked patch_context_tool.py - an Unsloth Studio
  llama-server helper, NOT project code; leave untracked)

## Key facts learned (don't re-derive)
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
  DECISIONS.md (D-S2e-3, D-S2c-6, D-S2d-1) - do not re-derive or retune.
- Probe build line (throwaway probes): "C:/Users/admin/tools/
  vrx-toolchain/zig-cc.bat" -Iengine <probe> engine/core/*.c
  engine/math/*.c engine/physics/*.c -o build/x.exe (zig-cc not on
  PATH; -fsyntax-only cross-compiles fail - compile .o).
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
- web_extract is broken in this environment - fetch external docs with
  curl to an ABSOLUTE scratch path ($TMPDIR does not persist between
  terminal calls): C:/Users/admin/AppData/Local/Temp/unsloth-hermes-
  z99ygx21/cache/scratch

## Handoff prompt (paste this to resume)
Read memory/PROTOCOL.md and follow it. memory/ is the authoritative record
of this project's progress, not this conversation.
1. Read memory/CURRENT_STATE.md, then memory/DECISIONS.md.
2. Verify the recorded state against reality (git status + the
   verification commands in CURRENT_STATE.md). Reconcile memory first
   if it differs.
3. Resume from the recorded "Next action": the S3a verification pass
   per docs/tasks/S3_pc_renderer.md (checklist reconciliation, runtime
   window check, Linux cross-build, ROADMAP tick + checkpoint). The
   renderer implementation is committed (dc03caa) and ctest is green -
   do NOT re-fix the SEGFAULT (D-S3-10). Milestone 2 is CLOSED
   (D-S2e-5). Bounded reads: this file + the task doc + DECISIONS.md
   D-S3-1..10.
Current task: S3a verification pass; M2 closed; renderer committed + green.