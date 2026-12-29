#!/usr/bin/env bash
# SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
# SPDX-License-Identifier: GPL-2.0-or-later
#
# Copies the game's files, and only those, to a folder: the "powerslave"
# folder of an SD card in a card reader.
#   tools/copy-data.sh <folder with STUFF.DAT> <card>/powerslave
#
# The Steam release has them in PowerslaveCE/PWRSLAVE: 37 MB of game, 60 MB
# of music.

set -euo pipefail

if [ $# -ne 2 ]; then
    sed -n '5,11s/^# \{0,1\}//p' "$0"
    exit 2
fi
from=$1 to=$2

shopt -s nocaseglob nullglob
stuff=("$from"/stuff.da[t])
if [ ${#stuff[@]} -ne 1 ]; then
    echo "No STUFF.DAT in $from" >&2
    exit 1
fi
mkdir -p "$to/music"
cp -u "$from"/stuff.da[t] "$from"/book.mo[v] "$from"/demo.vc[r] "$to/"
music=("$from"/musi[c]/*.ogg)
[ ${#music[@]} -eq 0 ] || cp -u "${music[@]}" "$to/music/"
sync
du -sh "$to"
