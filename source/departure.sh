#!/bin/zsh
# Encode only the revised sequence and preserve the previous master up to
# the IDR frame at 35 seconds. render.sh rebuilds independently from scratch.
set -euo pipefail
cd "${0:A:h}"
sourcefilm=../../Departure-03/Quest-Departure-03.mp4
width=${1:-2880}
dir=$(mktemp -d /private/tmp/Quest-04.XXXXXX)
echo "$dir"
master=../Quest-Departure-04.mp4
zsh build.sh
ffmpeg -v error -nostdin -i "$sourcefilm" -map 0:v -map_metadata -1 -map_chapters -1 -frames:v 840 -c copy "$dir/opening.mp4"
./film "$width" movie 24 840 2016 | ffmpeg -nostdin -v error -f rawvideo -pix_fmt rgba -s "${width}x$((width/2))" -framerate 24 -i - -map 0:v -c:v libx264 -preset fast -threads 6 -tune animation -crf 15 \
 -vf "scale=1920:960:flags=lanczos:out_color_matrix=bt709,format=yuv420p" -colorspace bt709 -color_trc bt709 -color_primaries bt709 \
 -force_key_frames '0,15,20,21.46,25,31.708,41' -g 72 "$dir/flight.mp4"
echo
printf "file 'opening.mp4'\nduration 35.0\nfile 'flight.mp4'\n" > "$dir/shots.txt"
ffmpeg -nostdin -v warning -y -f concat -i "$dir/shots.txt" -i "$sourcefilm" -f ffmetadata -i chapters.ffmeta -map 0:v -map 1:a -map_metadata 2 -map_chapters 2 -c copy -movflags +faststart "$master"
zsh takeoff.sh
# Clean up just the three intermediate files in the private working directory.
unlink "$dir/opening.mp4"
unlink "$dir/flight.mp4"
unlink "$dir/shots.txt"
rmdir "$dir"
