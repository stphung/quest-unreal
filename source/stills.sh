#!/bin/zsh
set -eu
cd "${0:A:h}/.."
i=0
for t in 4.9 21.8 31.88 47.8 51.82 64.64 74.02 79.63; do
 ffmpeg -v error -y -ss "$t" -i Quest-Departure-02.mp4 -vf scale=400:200 -frames:v 1 -q:v 2 shot$i.jpg
 i=$((i+1))
done
ffmpeg -v error -y -ss 74.14 -i Quest-Departure-02.mp4 -frames:v 1 -q:v 2 lookback.jpg
