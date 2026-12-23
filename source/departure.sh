#!/bin/zsh
# The 04 master has independent keyframes at the profile reveal and
# the wide shot. Keep the edits outside frames [1601,1824) lossless.
set -euo pipefail
cd "${0:A:h}"
sourcefilm=../../Departure-04/Quest-Departure-04.mp4
width=${1:-2880}
dir=$(mktemp -d /private/tmp/Quest-05.XXXXXX)
echo "$dir"
master=../Quest-Departure-05.mp4
zsh build.sh
ffmpeg -v error -nostdin -i "$sourcefilm" -map 0:v -map_metadata -1 -map_chapters -1 -frames:v 1601 -c copy "$dir/opening.mp4"
ffmpeg -v error -nostdin -ss 76 -i "$sourcefilm" -map 0:v -map_metadata -1 -map_chapters -1 -c copy "$dir/ending.mp4"
./film "$width" movie 24 1601 1824 | ffmpeg -nostdin -v error -f rawvideo -pix_fmt rgba -s "${width}x$((width/2))" -framerate 24 -i - -map 0:v -c:v libx264 -preset fast -threads 6 -tune animation -crf 15 \
 -vf "scale=1920:960:flags=lanczos:out_color_matrix=bt709,format=yuv420p" -colorspace bt709 -color_trc bt709 -color_primaries bt709 \
 -force_key_frames '0' -g 72 "$dir/flight.mp4"
echo
printf "file 'opening.mp4'\nduration 66.708333\nfile 'flight.mp4'\nduration 9.291667\nfile 'ending.mp4'\n" > "$dir/shots.txt"
ffmpeg -nostdin -v warning -y -f concat -i "$dir/shots.txt" -i "$sourcefilm" -f ffmetadata -i chapters.ffmeta -map 0:v -map 1:a -map_metadata 2 -map_chapters 2 -c copy -movflags +faststart "$master"
zsh takeoff.sh
# Clean up just the four intermediate files in the private working directory.
unlink "$dir/opening.mp4"
unlink "$dir/flight.mp4"
unlink "$dir/ending.mp4"
unlink "$dir/shots.txt"
rmdir "$dir"
