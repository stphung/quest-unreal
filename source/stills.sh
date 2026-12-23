#!/bin/zsh
set -eu
cd "${0:A:h}/.."
i=0
for t in 4.9 21.8 31.88 47.8 51.82 59.94 61.95 69.12 77.58 91.97 96.41; do
 ffmpeg -v error -y -ss "$t" -i Quest-Departure-06.mp4 -vf scale=400:200 -frames:v 1 -q:v 2 shot$i.jpg
 i=$((i+1))
done
ffmpeg -v error -y -ss 91.95 -i Quest-Departure-06.mp4 -frames:v 1 -q:v 2 lookback.jpg
ffmpeg -v error -y -ss 68.91 -i Quest-Departure-06.mp4 -frames:v 1 -q:v 2 Ignition.jpg
