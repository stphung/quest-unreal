#!/bin/zsh
set -euo pipefail
cd "${0:A:h}"
zsh build.sh
width=${1:-2880}
./film "$width" movie 24 0 2016 | ffmpeg -nostdin -v error -y -f rawvideo -pix_fmt rgba -s "${width}x$((width/2))" -framerate 24 -i - -i music-72s-*.wav -f ffmetadata -i chapters.ffmeta \
 -filter_complex "[1:a]asplit=2[slow][rest];[slow]atrim=end=22.64,atempo=0.6470588235,apad,atrim=duration=34.6[s];[rest]atrim=start=21.95,asetpts=PTS-STARTPTS[r];[s][r]acrossfade=d=0.65,volume='if(lt(t,34.15),9,if(lt(t,35),1+(35-t)*9.41,if(lt(t,52),1.20,1)))':eval=frame,afade=t=out:st=79.8:d=2.2,apad,atrim=duration=84[a]" -map 0:v -map "[a]" -map_metadata 2 -map_chapters 2 -c:v libx264 -preset fast -threads 6 -tune animation -crf 15 \
 -vf "scale=1920:960:flags=lanczos:out_color_matrix=bt709,format=yuv420p" -colorspace bt709 -color_trc bt709 -color_primaries bt709 \
 -force_key_frames '0,18,29,35,50,55,56.46,60,66.708,76' -g 72 \
 -c:a aac -b:a 256k -movflags +faststart ../Quest-Departure-05.mp4
zsh takeoff.sh
