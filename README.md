# Project VRX

An original arcade racing game (Virtua Racing-inspired, Sega Saturn target)
with a portable C99 fixed-point simulation core. See
`Project_VRX_Technical_Specification_v0.1.md` for the specification and
`ROADMAP.md` for the current subproject plan (`docs/tasks/` holds task lists).

**AI sessions: read `memory/PROTOCOL.md` first.** This project uses a persistent
working-memory protocol (sessions are context-limited): `memory/CURRENT_STATE.md`
holds the live state and the exact next action, `memory/DECISIONS.md` is the
append-only decision log, `memory/checkpoints/` holds milestone snapshots.
Verify recorded state against reality (git + build/tests) before resuming work.
`AGENTS.md` carries the same pointer for agent harnesses.

## Building (PC development)

Requirements: CMake >= 3.16, Ninja, and a C99 compiler.

This machine uses LLVM `zig cc` as the compiler via a batch wrapper
(`C:\Users\admin\tools\vrx-toolchain\zig-cc.bat`, created by
`tools/setup_toolchain.bat`). Configure like this:

```bat
cmake -S . -B build -G Ninja -DCMAKE_C_COMPILER=C:\Users\admin\tools\vrx-toolchain\zig-cc.bat
cmake --build build
```

Or with a standard compiler (gcc/clang/MSVC), omit `-DCMAKE_C_COMPILER`.

## Running

```bat
build\vrx.exe        (minimal PC executable)
build\vrx_tests.exe  (automated tests)
ctest --test-dir build   (via CTest)
```

## Layout

``` text
engine/     shared, platform-independent code (math, physics, world, ...)
platforms/  per-platform code (pc/ now; saturn/, sega32x/ later)
tests/      automated PC tests
docs/       specification, conventions, task lists
assets/     cars, tracks, textures
tools/      helper scripts (track editor, converters - later)
```
