#!/bin/bash
# Build the Saturn disc image into build-saturn/ (S4-1, docs/saturn_build.md).
# Runs inside WSL, from the repo root on Windows:
#   wsl -d Ubuntu-24.04 -u vrx -- bash tools/saturn_build.sh [clean]
set -eo pipefail
cd "$(dirname "$0")/.."
# The Windows PATH entries contain spaces, which YAUL's makefiles reject.
export PATH=/usr/local/bin:/usr/bin:/bin
source "$HOME/.yaul.env"
export NOCOLOR=1
[ "$1" = clean ] && rm -rf build-saturn/obj
mkdir -p build-saturn
make -C platforms/saturn 2>&1 | tee build-saturn/build.log
"$YAUL_INSTALL_ROOT/bin/$YAUL_ARCH_SH_PREFIX-size" build-saturn/obj/vrx.elf
ls -l build-saturn/vrx.iso build-saturn/vrx.cue
