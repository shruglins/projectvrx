# Saturn build (S4)

The disc compiles the same `engine/` files as the PC game, in place, plus
`platforms/saturn/`. Output goes to `build-saturn/` (ignored by git).

## Tools (installed on the owner's PC, D-S4-1)

| Tool | Version | Where |
|---|---|---|
| WSL2 | Ubuntu 24.04, user `vrx` | distro `Ubuntu-24.04` |
| SH-2 compiler | GCC 14.2.0 (`sh2eb-elf`) | `/opt/tool-chains/sh2eb-elf` |
| YAUL | develop `e509124d` | installed next to the compiler; settings in `~/.yaul.env` |
| Ymir | 0.4.3 | `C:\Users\admin\tools\ymir-0.4.3` |

BIOS files are the owner's and stay outside the repo. Never commit them.

## Commands (from the repo root, Windows)

Build:

```powershell
wsl -d Ubuntu-24.04 -u vrx -- bash tools/saturn_build.sh
```

`clean` as an argument rebuilds everything; do that after changing the
Makefile. Result: `build-saturn/vrx.cue` + `vrx.iso`. The disc also holds LOW.BIN, the part
of the program that runs from low work RAM (D-LOW-1).

Run a check without touching the keyboard (the disc reports back to the
script, which prints the text and can save pictures). `-Command 1` is the
determinism check, `-Command 2` drives one lap with the test driver (about a
minute) and reports the lap time, final state and the time of every stage.
`-Command 2,5` adds five simulated and drawn cars as a load test,
`-Command 2,0,1` shows the stage times on the screen as well.
`-Command 3` drives the first 15 s of the real six-car race after the release,
the worst case (cars packed together), and checks the result against the PC
(`-Command 3,30` takes 30 s, without the check). `-Command 4` is the same on
the off-road figure 8 (`-Command 4,30` too). `-Command 5` drives one lap of the
figure 8 alone, from the grid, and checks it against the PC; `-Command 5,6`
drives it with all six cars (about 80 seconds each). `-Command 6,S,C,T`
drives the pre-race menus with the pad replaced by a script: screen S 0 main,
1 car (car C selected), 2 circuit (circuit T selected) stays 20 s for
pictures (`-ShotAt 14`); S 3 picks car C and circuit T and then runs the
first 15 s of that race exactly like commands 3 and 4, with their check.
`-Command 7,C,M` is the same 15 s race on circuit C (0 test, 1 figure 8,
2 Sidewinder, 3 Maple Valley, 4 Trial Mountain,
5 Big Dukes, checked against the PC too) with
camera M (0 chase, 1 top-down, 2 top-down turning, 3 whole circuit, 4 map)
and reports how long the camera's setup took (D-CAMSW-4); `-Command 7,3,0,15,1`
is Maple Valley at night (D-NGT-5: `-Command 7,C,M,S,N,W`, S seconds, N 1 for
night). `-Command 8,C,S`
drives S seconds on circuit C with the pad replaced by a clock, shows the
replay of it and compares both results (D-CRR-13). The last number, W, of 7 and
8 (`-Command 8,C,S,W`) is the weather: 1 rain, 2 heavy rain (D-RAIN-8); night
races are always dry (D-NGT-7). One more number, H, is high-res:
`-Command 7,C,M,S,N,W,1` and `-Command 8,C,S,W,1` (D-OPT-2). `-Command 6,4`
shows the options screen and `-Command 6,5` its list of controls (D-OPT-4). With a disc built by
`tools/saturn_build.sh profile` it also lists the time of each part of the
physics and the drawing; those timers cost a little, so take whole-picture
times from a normal disc.

The second SH-2 draws the cars of the picture (D-SFD-2) and then runs the
race physics, one picture ahead of the drawing
(D-S5-33, `platforms/saturn/sat_slave.c`). In the report "physics" is the
time the first CPU waits for it and "CPU 2" the second CPU's work per
picture; the driven-laps check (command 2) still runs on one CPU.

```powershell
powershell -ExecutionPolicy Bypass -File tools\saturn_run.ps1 -Command 2 -Seconds 200 -Shot build-saturn\shot.png
```

Play it:

```powershell
C:\Users\admin\tools\ymir-0.4.3\ymir-sdl3.exe -p C:\Users\admin\tools\ymir-0.4.3 build-saturn\vrx.cue
```

The disc runs at 352x240 (D-S5-34). The old 320x224 disc:
`wsl -d Ubuntu-24.04 -u vrx -- env VRX_WIDE=0 bash tools/saturn_build.sh clean`.

The disc starts with the pre-race menus (D-MENU-1..3): D-pad moves, A, C or
START selects, B goes back. ARCADE, then a car, a circuit, on asphalt
day or night (D-NGT-5), and by day the weather (dry, rain, heavy rain, D-RAIN-6)
starts the race. In a career the weather is
drawn for every race and shown on the career screen. In Ymir's default keys: WASD, J/L (or F/G/H) select, K back.

Race pad: left/right steer, A or C throttle, B brake and, held at a standstill,
reverse (D-CRR-8), START the pause menu (continue, restart, quit, D-PAU-1), R, Z or X held looks back
(D-CRR-11), Y the next car. With L held: Y the next circuit and a new race on
it, X the stage times on or off, R or Z the determinism check. L alone (when
let go) the next camera:
chase, top-down north up, top-down turning with the car, whole circuit,
circuit map, then chase again (D-CAMSW-1; on the PC the key V). In Ymir's default bindings, look back is
E or O on the keyboard and the right shoulder button (Saturn Z) or right
trigger (Saturn R) on a gamepad; L is Q or the left trigger. The disc starts on the test circuit; the others
are the off-road figure 8 (below 30 FPS at times with six cars,
D-S5-30), the arena tracks Sidewinder (D-SW-1) and Big Dukes (D-BD-1), Maple Valley and Trial
Mountain (D-ASP-1; frame rate not measured yet). Ymir's keyboard bindings are under Settings, Input.

## Career mode on the disc

CAREER on the main screen (D-CRR-4) uses the same menu buttons. In a career
race the pad drives as above, L held with X shows the stage times and L alone
changes the camera, but the next car, next circuit and determinism check are
off. START opens the pause menu there too; RESTART starts the race again and counts
nothing, QUIT counts as last place. After the finish START, or five seconds, goes on to the result (after an
arcade race to the race-over screen, D-CRR-10); both offer WATCH REPLAY
(D-CRR-13), which START, A, B or C ends.

The career is saved in the console's internal backup RAM as the file
`VRXCAREER01` ("VRX CAREER", 64 bytes) after every race, purchase and repair,
through the BIOS backup library (`platforms/saturn/sat_save.c`, D-CRR-5). The
console's own memory screen can copy or delete it. The disc never formats the
backup RAM; without room for the file the career plays on unsaved. The date of
the file is fixed. Under the test runner nothing is loaded or saved.

## Options

OPTIONS on the main screen has HIGH-RES (D-OPT-1, off at first): races and
replays in 704x480 interlaced instead of 352x240, menus stay at 352x240
(D-OPT-2). The setting is saved in the backup RAM as `VRXOPTION01`.
CONTROLS lists what each button does in a race (D-OPT-4).

## Sky picture

`SKY.BIN` on the disc is `assets/sky/saturn/sky.bin`, the picture behind the
race on the VDP2 (D-SKY-1, `platforms/saturn/sat_sky.c`). `tools/gen_sky.py`
(numpy and Pillow) paints it; run that only to change the picture.

## Music

The two race songs are audio tracks 2 and 3 of the disc (D-CRR-12), one per
race in turn. `tools/saturn_build.sh` makes them once from `assets/music/*.mp3`
with `build/vrx_song_tracks.exe`, so build the PC target first; without it the
disc has no music and the build says so. The `audio-tracks` folder belongs
beside `vrx.cue` and `vrx.iso`: copy all three.

Credit (required by the licence): guitars and bass are tonejs-instruments
samples (guitar-electric, bass-electric) collected by nbrosowsky
(github.com/nbrosowsky/tonejs-instruments), Creative Commons Attribution 3.0
(https://creativecommons.org/licenses/by/3.0/), re-pitched, distorted, mixed.
The rest is in `assets/music/CREDITS.txt`.

## Determinism check

`engine/core/vrx_determinism.c` holds a scripted 1800-tick run with the three
state hashes it must give, a one-lap driven run with its lap time and final
hash, and the race starts and figure-8 laps of runner commands 3 to 5. The PC
tests (suites 16 and 19) and the disc both compare against those
tables, so a change on either side is caught.

## How the runner talks to the disc (D-S4-12)

`tools/saturn_run.ps1` starts Ymir with a private profile in
`build-saturn/ymir-profile` (SH-2 cache emulation on, sound off). It puts a
marker and up to 8 command bytes in that profile's backup RAM; the disc
(`platforms/saturn/sat_host.c`) writes its report next to them. Without the
marker the disc writes nothing, so the saves on a real console are safe.
`-NoMarker` tests exactly that.
