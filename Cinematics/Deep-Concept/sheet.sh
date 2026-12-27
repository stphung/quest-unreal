#!/bin/bash
# Tile test stills. ./sheet.sh COLUMNS shot:frame shot:frame ...
set -euo pipefail
cd "$(dirname "$0")"
cols=$1; shift
in=(); f=""; i=0
for x in "$@"; do in+=(-i "cache/tests/${x%%:*}/$(printf %04d "${x##*:}").png"); f+="[$i]scale=960:540:force_original_aspect_ratio=decrease,pad=960:540:-1:-1[a$i];"; i=$((i+1)); done
g=""; for ((k=0;k<i;k++)); do g+="[a$k]"; done
if [ $i = 1 ]; then ffmpeg -v error -y "${in[@]}" -vf scale=1600:-1 cache/sheet.png; exit; fi
l=""; for ((k=0;k<i;k++)); do l+="$((k%cols*960))_$((k/cols*540))|"; done
ffmpeg -v error -y "${in[@]}" -filter_complex "$f${g}xstack=inputs=$i:layout=${l%|}:fill=black" -frames:v 1 cache/sheet.png
