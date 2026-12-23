#!/bin/zsh
# Reuse the approved launch lead-in and flight from independent keyframes.
set -euo pipefail
cd "${0:A:h}"
sourcefilm=../../Departure-05/Quest-Departure-05.mp4
width=${1:-2880}
dir=$(mktemp -d /private/tmp/Quest-06.XXXXXX)
echo "$dir"
master=../Quest-Departure-06.mp4
zsh build.sh
zsh mix.sh "$dir"
ffmpeg -v error -nostdin -i "$sourcefilm" -map 0:v -map_metadata -1 -map_chapters -1 -frames:v 1320 -c copy "$dir/opening.mp4"
ffmpeg -v error -nostdin -ss 63 -i "$sourcefilm" -map 0:v -map_metadata -1 -map_chapters -1 -c copy "$dir/ending.mp4"
./film "$width" movie 24 1320 1944 | ffmpeg -nostdin -v error -f rawvideo -pix_fmt rgba -s "${width}x$((width/2))" -framerate 24 -i - -map 0:v -c:v libx264 -preset fast -threads 6 -tune animation -crf 15 \
 -vf "scale=1920:960:flags=lanczos:out_color_matrix=bt709,format=yuv420p" -colorspace bt709 -color_trc bt709 -color_primaries bt709 \
 -force_key_frames '0,3,5.542,8.333,11.667,15.542,17.25,19.5,22.25,23.167' -g 72 "$dir/flight.mp4"
echo
printf "file 'opening.mp4'\nduration 55.0\nfile 'flight.mp4'\nduration 26.0\nfile 'ending.mp4'\n" > "$dir/shots.txt"
ffmpeg -nostdin -v warning -y -f concat -i "$dir/shots.txt" -i "$dir/mix.wav" -f ffmetadata -i chapters.ffmeta -map 0:v -map 1:a -map_metadata 2 -map_chapters 2 -c:v copy -c:a aac -b:a 256k -movflags +faststart "$master"
zsh takeoff.sh
# Clean up just the intermediate files in the private working directory.
unlink "$dir/opening.mp4"
unlink "$dir/flight.mp4"
unlink "$dir/ending.mp4"
unlink "$dir/shots.txt"
unlink "$dir/score.wav"
unlink "$dir/mix.wav"
rmdir "$dir"
