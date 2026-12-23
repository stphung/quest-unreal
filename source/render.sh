#!/bin/zsh
set -euo pipefail
cd "${0:A:h}"
zsh build.sh
width=${1:-2880}
./film "$width" movie 24 0 1728 | ffmpeg -nostdin -v error -y -f rawvideo -pix_fmt rgba -s "${width}x$((width/2))" -framerate 24 -i - -i music-72s-*.wav -f ffmetadata -i chapters.ffmeta \
 -map 0:v -map 1:a -map_metadata 2 -map_chapters 2 -c:v libx264 -preset fast -threads 6 -tune animation -crf 15 \
 -vf "scale=1920:960:flags=lanczos:out_color_matrix=bt709,format=yuv420p" -colorspace bt709 -color_trc bt709 -color_primaries bt709 \
 -af "volume='if(lt(t,22.15),9,if(lt(t,23),1+(23-t)*9.41,if(lt(t,40),1.20,1)))':eval=frame,afade=t=out:st=67.8:d=2.2" \
 -c:a aac -b:a 256k -movflags +faststart ../Quest-Departure.mp4
