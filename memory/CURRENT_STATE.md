# CURRENT_STATE - Project VRX

Last updated: 2026-12-16 00:36 (session 10)

## Where we are
S3 KICKOFF COMPLETE (2026-12-16). M2 closed (D-S2e-5, session 9). Owner
approved Proposal 1 (CPU software renderer; gate lifted 2026-12-15) +
small3dlib. Task doc docs/tasks/S3_pc_renderer.md written (S3a-S3d
slices, D-S3-5); no-code decision pass recorded as D-S3-1..7 in
DECISIONS.md; ROADMAP S3 section + decision log reconciled. Tree green
at kickoff: build no-op, ctest 1/1 (9 suites / 70 tests / 160708
checks).

## Active task / Next action
S3a - renderer foundation (task doc "S3a" section). In order:
1. Probe: fetch the small3dlib single header, compile a throwaway probe
   under zig cc with -Wall -Wextra -Werror (upstream lists Windows
   among tested platforms; this toolchain unverified) - exploration
   budget item, PROTOCOL v5.
2. Vendor the header under third_party/small3dlib/ (pin upstream commit
   in a comment).
3. CMake: FetchContent SDL2 (pinned release tag; first configure needs
   network); new portable render target (engine/graphics/vrx_render.c,
   no SDL, linked into vrx + vrx_tests); platforms/pc/pc_render.c =
   SDL2 present glue (_WIN32-guarded, D-S3-7); add -Wall -Wextra
   -Werror to the vrx exe target (D-S2e-1 backlog).
4. vrx_render.h/.c interface (init/resize/frame/shutdown + scene
   struct; reads vrx_sim_state, NEVER writes); tests/test_render.c
   headless smoke test (suite 10, all platforms); placeholder box car +
   ground/grid from sim state; minimal follow camera; per-stage CPU
   timing output (collect/transform/rasterize/present, D-S3-6).
Exit (S3a): window opens; car visibly moves/rotates with keyboard
input; stage timings print; ctest green (10 suites); Linux cross-build
of vrx_core + tests still green; frozen S2c/S2d physics untouched.
Bounded reads for the next session: this file + docs/tasks/
S3_pc_renderer.md + DECISIONS.md D-S3-1..7. Do not reopen S2 scope;
do not retune S2c/S2d (frozen, validated, green).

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
  (expect 1/1 PASS; 9 suites / 70 tests / 160708 checks)
- git log --oneline -3 / git status --short (expect clean except the
  intentionally-untracked patch_context_tool.py)

## Key facts learned (don't re-derive)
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

## Tooling (meta)
- Context detection: `python tools/check_context.py`. ContextLimit=124160.
  Session 10: 46% at kickoff (post-compaction reset); hard deadline
  >=80% = state writes + commits only, no new code edits.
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
3. Resume from the recorded "Next action": S3a - renderer foundation
   per docs/tasks/S3_pc_renderer.md + decisions D-S3-1..7. Start with
   the small3dlib zig cc compile probe, then vendor + CMake wiring.
   Milestone 2 is CLOSED (D-S2e-5): do not reopen S2 scope. Bounded
   reads: this file + the task doc + DECISIONS.md D-S3-1..7.
Current task: S3a renderer foundation; M2 closed; S3 decision pass done.