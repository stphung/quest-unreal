#!/bin/zsh
set -eu
cd "${0:A:h}/.."
i=0
for t in 3.98 15.45 29.7 41.6 50 59.8 65.8; do
 ffmpeg -v error -y -ss "$t" -i Quest-Departure.mp4 -vf scale=400:200 -frames:v 1 -q:v 2 shot$i.jpg
 i=$((i+1))
done
ffmpeg -v error -y -ss 61.95 -i Quest-Departure.mp4 -frames:v 1 -q:v 2 lookback.jpg
