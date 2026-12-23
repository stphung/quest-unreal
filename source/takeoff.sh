#!/bin/zsh
# A forced keyframe at 55 seconds allows a lossless video extract.
set -euo pipefail
cd "${0:A:h}"
ffmpeg -nostdin -v error -y -ss 55 -i ../Quest-Departure-04.mp4 -map 0:v -map 0:a -map_metadata -1 -map_chapters -1 -c:v copy -c:a aac -b:a 256k -t 29 -movflags +faststart ../Departure-Takeoff.mp4
