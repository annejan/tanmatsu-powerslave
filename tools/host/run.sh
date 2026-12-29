#!/bin/sh
# SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
# SPDX-License-Identifier: GPL-2.0-or-later
#
# Builds the game for this PC from the badge's sources and runs a test script
# (components/exhumed/port/ps_autorun.cpp) with it. No window, no speaker.
#
#   tools/host/run.sh <build folder> <the game's folder> <script> [cmake options]
#
# The pictures (shotNN.bmp), the sound (sound.wav) and the settings end up in
# <build folder>/sd/powerslave. The game's folder is only read.
set -e
here=$(cd "$(dirname "$0")" && pwd)
build=$1
game=$(cd "$2" && pwd)
script=$(realpath "$3")
shift 3
cmake -S "$here" -B "$build" "$@" >"$build.log"
cmake --build "$build" -j "${JOBS:-1}" >>"$build.log" || { tail -30 "$build.log"; exit 1; }
data=$build/sd/powerslave
mkdir -p "$data/music"
rm -f "$data"/shot*.bmp
# The card does not tell upper case from lower case, a PC does.
ln -sf "$game/STUFF.DAT" "$data/STUFF.DAT"
for f in "$game"/BOOK.MOV "$game"/DEMO.VCR; do
    [ ! -f "$f" ] || for name in "$(basename "$f")" "$(basename "$f" | tr A-Z a-z)"; do ln -sf "$f" "$data/$name"; done
done
for f in "$game"/MUSIC/*.ogg; do
    [ ! -f "$f" ] || ln -sf "$f" "$data/music/$(basename "$f")"
done
cp "$script" "$data/autorun.txt"
exec "$build/powerslave"
