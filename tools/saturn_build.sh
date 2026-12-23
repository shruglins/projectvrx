#!/bin/bash
# Build the Saturn disc image into build-saturn/ (S4-1, docs/saturn_build.md).
# Runs inside WSL, from the repo root on Windows:
#   wsl -d Ubuntu-24.04 -u vrx -- bash tools/saturn_build.sh [clean|profile]
# profile: a disc with timers inside the engine, for measurements only.
set -eo pipefail
cd "$(dirname "$0")/.."
# The Windows PATH entries contain spaces, which YAUL's makefiles reject.
export PATH=/usr/local/bin:/usr/bin:/bin
source "$HOME/.yaul.env"
export NOCOLOR=1
stamp=build-saturn/obj/.profile
# The two kinds of disc do not share object files.
if [ "$1" = clean ] || [ "$1" = profile ] || [ -e "$stamp" ]; then
    rm -rf build-saturn/obj
fi
mkdir -p build-saturn
if [ "$1" = profile ]; then
    mkdir -p build-saturn/obj
    touch "$stamp"
    export VRX_PROFILE=1
fi
# The race songs as audio tracks (D-CRR-12): decoded by a small Windows program
# of the PC build, once. YAUL lists the files of this folder in the cue file.
tracks=build-saturn/audio-tracks
songs="cliff-road-charge midnight-headland"
tool=build/vrx_song_tracks.exe
n=2
mkdir -p "$tracks"
for song in $songs; do
    mp3=assets/music/$song.mp3
    raw=$tracks/track-0$n-$song.raw
    if [ ! -s "$raw" ] || [ "$mp3" -nt "$raw" ]; then
        if [ -e "$tool" ]; then
            "./$tool" "$mp3" "$raw"
        else
            echo "WARNING: no $tool (PC build first): no music on this disc"
        fi
    fi
    n=$((n + 1))
done
rm -f build-saturn/vrx.cue # YAUL does not renew it by itself
make -C platforms/saturn 2>&1 | tee build-saturn/build.log
"$YAUL_INSTALL_ROOT/bin/$YAUL_ARCH_SH_PREFIX-size" build-saturn/obj/vrx.elf
# The sizes above count low work RAM (sat_lwram.h) as bss too.
end=$(awk '$3 == "___end" { print $1 }' build-saturn/obj/vrx.sym)
echo "high work RAM free: $((0x06100000 - (0x$end & 0x0FFFFFFF))) bytes"
low=$(awk '$3 == "_sat_low_uncached_end" { print $1 }' build-saturn/obj/vrx.sym)
echo "low work RAM free: $((0x20300000 - 0x$low)) bytes"
ls -l build-saturn/vrx.iso build-saturn/vrx.cue
