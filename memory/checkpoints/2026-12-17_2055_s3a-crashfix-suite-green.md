# Checkpoint 2026-12-17 20:55 - S3a SEGFAULT fixed; suite 10 green; implementation committed

Session 13. Inherited the dead session's uncommitted S3a tree (renderer
core + SDL2 present + suite 10) with vrx_tests SEGFAULT (exit 139) at
render_follow_camera_smoke - the first vrx_render_frame call.

Diagnosis (no debugger on the machine; lldb broken, no gdb):
- Localized the crash with unbuffered stdout (setvbuf _IONBF in main):
  all 9 prior suites passed; the render suite died on its first test.
- Read small3dlib.h's draw path: S3L_model3DInit's counts are VERTEX/
  TRIANGLE counts (_S3L_projectVertex: triangles[ti*3+v], vertices[vi*3+
  axis]); the inherited init passed component counts (car 48/72, ground
  12/6) -> drawScene read past the index arrays -> garbage vertex
  indices (<=65535) -> OOB reads ~786 KB past g_car_verts -> SIGSEGV.

Fixes (engine/graphics/vrx_render.c), committed as dc03caa together
with the whole S3a tree:
- Counts corrected: car 16/24, ground 4/2.
- Car triangle table completed: 12 nose triangles added (body winding
  mirrored +8); the inherited table had only body tris, zero-filling 12
  degenerate entries and leaving verts 8-15 unreferenced.
- Defensive bounds guard in vrx_render_pixel.
- Temp debug setvbuf reverted from test_main.c before commit.

Verified: build clean (-Werror); vrx_tests exit 0; ctest 1/1 PASS;
suite 10 = 6 tests / 19 checks green, including render_yaw_sign_right
(pins D-S3-8). patch_context_tool.py left untracked (Unsloth helper,
intentional per session-11 note).

Next: S3a verification pass (CURRENT_STATE "Next action").