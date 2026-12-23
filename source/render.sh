#!/bin/zsh
set -euo pipefail
cd "${0:A:h}"
zsh build.sh
width=${1:-2880}
dir=$(mktemp -d /private/tmp/Quest-06-mix.XXXXXX)
zsh mix.sh "$dir"
./film "$width" movie 24 0 2448 | ffmpeg -nostdin -v error -y -f rawvideo -pix_fmt rgba -s "${width}x$((width/2))" -framerate 24 -i - -i "$dir/mix.wav" -f ffmetadata -i chapters.ffmeta \
 -map 0:v -map 1:a -map_metadata 2 -map_chapters 2 -c:v libx264 -preset fast -threads 6 -tune animation -crf 15 \
 -vf "scale=1920:960:flags=lanczos:out_color_matrix=bt709,format=yuv420p" -colorspace bt709 -color_trc bt709 -color_primaries bt709 \
 -force_key_frames '0,18,29,35,50,55,58,60.542,63.333,66.667,70.542,72.25,74.5,77.25,78.167,81,84.708,94' -g 72 \
 -c:a aac -b:a 256k -movflags +faststart ../Quest-Departure-06.mp4
zsh takeoff.sh
unlink "$dir/score.wav"
unlink "$dir/mix.wav"
rmdir "$dir"
