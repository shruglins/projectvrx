# Decisions - options menu (owner task 2026-12-23)

Branch options-menu, on top of pause-menu 3233851 (not merged itself).

## D-OPT-1 - Options menu and its save - 2026-12-23 11:55 - by: owner (what), claude (how)

- Owner: "can we setup now the options menu [...] add a setting to
  enable/disable high-res resolution for saturn (highest possible resolution
  in races). I dont care as of now on performance".
- OPTIONS on the main menu of both machines: HIGH-RES ON/OFF, BACK. Select or
  left/right changes it. Off by default (Claude's choice).
- The PC shows HIGH-RES as SATURN ONLY and cannot change it; its window is
  not tied to a Saturn mode.
- `engine/core/vrx_options.c` packs 16 bytes with a checksum; the Saturn keeps
  them as backup file `VRXOPTION01`, beside the career. Wrong or missing file:
  the defaults. The PC saves nothing, as it has nothing to change yet.

## D-OPT-2 - High-res races on the Saturn, 704x480 - 2026-12-23 11:55 - by: claude

- 704x480 interlaced is the largest VDP2 picture on a normal TV. Races and
  replays only; menus and text pages stay at 352x240.
- VDP1's 8-bit 1024x256 framebuffer holds one field, so each picture is
  plotted twice, even and odd lines, by our own blank handlers in
  `sat_video.c` with two command lists in turn. YAUL's VDP1 sync idles.
- 8 bits: colours are codes into CRAM 512..767, handed out as they appear
  (253 at most, 114 the most seen). No Gouraud: at night a polygon has one
  light, the mean of its corners.
- The ground is a VDP1 quad (the back screen is all sky). VDP2 registers are
  kept with each picture and written when it first shows: do not call
  vdp2_sync in high-res.
- HUD and sky are the same pictures, enlarged twice. NBG2 cannot enlarge, so
  rain drops are finer and half as long.
- "fields late" in the runner's report: a field shown again because its plot
  was not ready.
- Checked: PC build, ctest (new "menu: options", "quads: double resolution"),
  8 s launch; incremental Saturn build, 23,820 bytes of high work RAM free. In
  Ymir: options screen; test circuit dry 8 s (238 pictures, 6 late, 96 fields
  late), heavy rain 5 s (11 late, 62 fields), Maple Valley at night 5 s (0,
  0), a replay of 5 s; back to 352x240 afterwards is right.
- Not checked: changing the setting with a pad, the save on the disc, the
  pause menu in high-res, the other circuits, a real Saturn, and frame rate
  beyond those seconds.

## D-OPT-3 - Red race in high-res: interrupts must keep MACH and MACL - 2026-12-23 2026-12-23 13:13 - by: claude

- Owner: "during a race every quad turned red except for those which are
  usually drawn in white" (options-menu disc in Ymir, high-res, dry, day).
- Read from the running Ymir's memory: g_code (sat_video.c, colour -> number)
  was full of 0x33, white of the HUD. All colours it covered became entry 51,
  a red; those above it (whites, light greys) were still right.
- Cause: the BIOS keeps R0..R7, PR and GBR around an SCU interrupt, not
  MACH/MACL. sat_video_blank_out multiplies for HI_LIST (1405 * 32 = 44960).
  It struck between the multiplication and its result for the width of a HUD
  digit (sat_hud.c glyph), so span() wrote 44960 pixels: x 304 + 44960 is
  exactly where the 0x33 end. Only high-res multiplies there; 352x240 never did.
- Fix: sat_irq.h, sat_irq_run saves both registers around the two blank
  handlers. New SCU handlers that may multiply go through it too. YAUL's own
  handlers in the disc do not multiply (looked at in the disassembly).
- The same accident could have changed any product on the first CPU, not only
  the HUD's. The physics of a race is on the second CPU, which has no such
  interrupts.
- Checked: PC build (nothing changed for it), ctest, 6 s launch; incremental
  Saturn build, 23,756 bytes of high work RAM free, both handlers save and
  restore in the disassembly. Ymir, high-res, test circuit, dry, six cars,
  10 s: colours right, 29 of 287 pictures late. The red picture itself was
  not provoked: it needs an interrupt at one exact instruction.

## D-OPT-4 - List of the race controls - 2026-12-23 17:32 - by: owner (what), claude (how)

- Owner: "in options menu there should be a menu to check each key/pad and
  what action does it do when racing, simple, a list will be enough, no need
  to have different schemes, just a viewer".
- OPTIONS has CONTROLS just before BACK, below TRANSMISSION. The PC lists its keyboard,
  the Saturn its pad (`vrx_menu.saturn`, before `high_res_works`). Select or
  back returns to the options.
- The lists are `g_keyboard` and `g_pad` in `vrx_menu_career.c`, written by
  hand from `pc_keys_poll` and `poll_keys` of pc_split.c (PC) and `pad_port`
  (Saturn): change them together.
- (ARCADE) marks what a career race ignores; the PC's R, M and C also work in a
  time trial, the Saturn's do not. (MANUAL) needs manual gears in the options.
- Two players: the PC's keys are split (W A S D and arrows); on the Saturn each
  has a pad. The camera, car, circuit and times buttons do nothing there.
- OPTIONS has four rows now, so the shared list closes up above the key line.
- Checked (2026-12-23 17:46, 6b631e4, with main 0dd05ce merged in): PC build, all 303 tests (run in
  parallel parts, not through ctest), 8 s launch; clean Saturn build, 97,544
  bytes of high work RAM free. Seen: OPTIONS and CONTROLS in Ymir at 352x240,
  and both of the PC drawn by vrx_menu_render. Not tried with a pad or keys.
