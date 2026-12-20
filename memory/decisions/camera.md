# Decisions - close chase camera (owner task 2026-12-20)

Not an S5 slice: an owner task ("change the camera to something similar to
this screenshot, the car you drive is much closer to the camera"; the
screenshot is Gran Turismo 1's chase view). Branch camera-closer-chase,
worktree .worktrees/camera-closer-chase (another session was working in the
main checkout).

## D-CAM-1 - Close, low chase view (2026-12-20 20:59) - by: claude

- Same camera on both machines, float on the PC (vrx_camera.c) and fixed
  point on the Saturn (vrx_camera_fx.c); the smoothing (D-S3-37, 49, 50)
  is untouched, only where the camera sits and looks:
  | | before (D-S3-37) | now |
  |---|---|---|
  | behind the car | 7.5 m + 0.05 m per m/s | 4.4 m + 0.02 m per m/s |
  | above the CoM | 2.8 m | 1.45 m |
  | looks ahead | 2.0 m + 0.15 m per m/s | 6.0 m + 0.1 m per m/s |
  | look-at height | 0.6 m | 0.9 m |
- Result: the car fills the lower middle (about 38 % of the width), the
  horizon sits a little above the middle, like the screenshot. The car's
  rear is about 2.1 m from the camera, far from the 0.5 m near plane.
- Picked from PC pictures of the real race (tools/camera_preview.c), four
  candidates side by side; 3.8 m was too close, 4.8 m too far.
- Fixed point: per-speed terms are speed / 50 and speed / 10. The Saturn
  camera stays within 0.3 mm of the float one (suite 18).
- Visual only: every race hash and lap result is unchanged.
- Tests adapted: suite 14 (camera starts more than 4 m behind; distance at
  speed within 4.3..5.6 m) and the recorded quad list of the race start
  (suite 18, 0x898784d2 -> 0x865022ce: different camera, different quads).

## D-CAM-2 - PC: exact depth per pixel (2026-12-20 20:59) - by: claude

- With S3L_FLAT 1 small3dlib gave a whole triangle one depth, the mean of
  its corners. From the close camera the big road triangle under the car
  (clipped at the near plane) then won over the car's lower body: on the
  PC the car looked sunk into the road, and the figure-8 picture test
  (suite 18) found 45636 wrong pixels against the Saturn (limit 16094).
- Now S3L_FLAT 0 with S3L_PERSPECTIVE_CORRECTION 1 (exact). Colours are
  still one per triangle.
- Overflow fix (cam-1b): the Windows debug build (zig cc, which traps
  signed overflow) stopped in S3L_interpolateFrom0 with mode 1:
  "103948 * 32751 cannot be represented in type 'S3L_Unit'" on large
  triangles near the camera. The Linux -O2 build had wrapped silently.
  Mode 2 (approximate, every 32 pixels) was tried and overflows too, in
  S3L_drawTriangle (b1PC, "-443 * 11669504"), so it was dropped. Kept mode
  1 and made that one product 64-bit in third_party/small3dlib/small3dlib.h
  (comment "VRX: ... (D-CAM-2)"). The debug ctest then passes with no
  other overflow, and the picture tests give the same counts as below.
  No green ground streaks on the far road (PC picture at tick 480,
  .worktrees/_camera_preview/pc/).
- With depth per pixel the huge ground quad (clipped at the near plane)
  streaked through the road far ahead, and showed above the figure 8's road
  where it dips below y = 0. So the ground is now drawn first in a pass of
  its own and the depth buffer is cleared before the rest: the ground never
  hides anything, like the Saturn's VDP2 ground.
- Cost on the PC (Linux container, -O2, 1200 frames of both circuits):
  1.77 ms -> 3.03 ms per frame, measured before the 64-bit fix; not
  measured again on Windows. Nothing changes on the Saturn.
- Side effect, better: the circuit-v1 picture test (suite 18) drops from
  3510 to 225 wrong pixels; the figure-8 test is at 15470 (limit 16107).

## D-CAM-3 - Checks (2026-12-20 20:59) - by: claude

Windows, owner's PC, branch camera-closer-chase (cam-1, cam-2, notes,
cam-1b on main a40b1fe).
- PC: own build dir in the worktree; the configure line also needs
  CMAKE_AR=zig-ar.bat and CMAKE_RC_COMPILER=windres.bat (vrx-toolchain),
  else windres is not found. Build OK; debug ctest 1/1 passed (after
  cam-1b; before it, the overflow of D-CAM-2 stopped vrx_tests).
  vrx_tests: "camera 0.0003 m, target 0.0002 m from the float camera";
  "race start quads 865022ce"; circuit v1 "225 of 12029262 pixels wrong";
  figure 8 "15470 of 8054355 pixels wrong".
- Saturn: disc builds (clean) before and after. Runner, normal disc, the
  same before -> after; every check SAME AS THE PC, same hashes:
  | command | race / state | avg ms | worst ms | late pictures | VDP1 avg/max ms |
  |---|---|---|---|---|---|
  | 3 race start | 873d4c00 | 28.1 -> 27.5 | 32.7 -> 31.9 | 0 -> 0 | 1.8/2.5 -> 2.5/3.9 |
  | 2 one lap | 2704 ticks, 3e1a6a03 | 16.2 -> 16.0 | 20.8 -> 20.6 | 0 -> 0 | 1.6/2.2 -> 2.3/3.2 |
  | 4 figure 8 start | b59f2d76 | 42.7 -> 41.5 | 57.7 -> 57.5 | 190/352 -> 174/361 | 1.6/2.6 -> 2.1/3.5 |
  The bigger car costs VDP1 about 1 ms more, but the CPU draws fewer
  quads (367 -> 357 at the race start), so the frame budget holds as
  before: the test circuit stays under 33.3 ms; the figure 8 was over
  before and still is (D-S5-30).
- Seen in the Saturn pictures: the bottom HUD panels now cover the lower
  part of the car (rear lights, bumper). For the owner's look.
- Pictures: .worktrees/_camera_preview/saturn/before*.png, after*.png
  (shots at 25 s, 35 s, lap at 40 s, figure 8 at 25 s; the shots taken
  when the disc is done are blank) and _camera_preview/pc/after_480.png,
  after_f8.png.

## D-CAM-4 - Accepted and merged (2026-12-20 21:34) - by: claude

Owner: "looks great, merge to main and push main". main fast-forwarded to
camera-closer-chase (cam-1, cam-2, cam-1b, notes) and pushed to origin.
The worktree .worktrees/camera-closer-chase and the branch stay in place.
