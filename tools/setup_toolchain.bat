@echo off
rem Creates the zig cc / zig ar compiler wrappers used by the PC build
rem on this machine. Adjust ZIG_DIR if the Zig installation moves.
set "ZIG_DIR=C:\Users\admin\tools\zig-x86_64-windows-0.17.1"
set "WRAP_DIR=C:\Users\admin\tools\vrx-toolchain"

if not exist "%ZIG_DIR%\zig.exe" (
  echo zig.exe not found at %ZIG_DIR%
  exit /b 1
)
if not exist "%WRAP_DIR%" mkdir "%WRAP_DIR%"

> "%WRAP_DIR%\zig-cc.bat" (
  echo @echo off
  echo setlocal
  echo set "ZIG_GLOBAL_CACHE_DIR=C:\Users\admin\tools\zig-cache"
  echo "%ZIG_DIR%\zig.exe" cc %%* -target x86_64-windows-gnu
)

> "%WRAP_DIR%\zig-ar.bat" (
  echo @echo off
  echo setlocal
  echo set "ZIG_GLOBAL_CACHE_DIR=C:\Users\admin\tools\zig-cache"
  echo "%ZIG_DIR%\zig.exe" ar %%*
)

echo Wrappers written to %WRAP_DIR%
echo Configure with:
echo   cmake -S . -B build -G Ninja ^
echo     -DCMAKE_C_COMPILER=%WRAP_DIR%\zig-cc.bat ^
echo     -DCMAKE_AR=%WRAP_DIR%\zig-ar.bat
