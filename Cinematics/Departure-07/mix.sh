#!/bin/bash
# Preserve the cut 06 score and its two synchronized control/engine recordings.
# Ridge.opus is a separate field, fabric, fibre and hull effects recording.
set -euo pipefail
cd "$(dirname "$0")"
dest="${1:-cache}"
mkdir -p "$dest"
zsh ../Departure-06/source/mix.sh "$dest"
ffmpeg -nostdin -v error -y -i "$dest/mix.wav" -i Ridge.opus -filter_complex "
[1:a]asplit=8[air][leaves][loom][bind][weight][latch][wind][slip];
[air]atrim=0:9.8,asetrate=38400,aresample=48000,volume=8.1,afade=t=in:d=1.15,afade=t=out:st=9:d=3[opening];
[leaves]atrim=0.3:9.7,asetpts=PTS-STARTPTS,pan=stereo|c0=c1|c1=c0,volume=6.2,afade=t=in:d=2.82,afade=t=out:st=7.5:d=1.82,adelay=9020:all=1[hill];
[loom]atrim=10.1:13.8,asetpts=PTS-STARTPTS,asetrate=35520,aresample=48000,volume=14,afade=t=in:d=0.5,afade=t=out:st=4.15:d=0.75,adelay=22470:all=1[silk];
[bind]atrim=13.83:15.33,asetpts=PTS-STARTPTS,asetrate=28900,aresample=48000,lowpass=f=1100,volume=.77,afade=t=in:d=0.29,afade=t=out:st=1.61:d=0.83,adelay=36460:all=1[roots];
[weight]atrim=16.99:22.86,asetpts=PTS-STARTPTS,volume=.44,afade=t=in:d=0.21,afade=t=out:st=4.5:d=1.21,adelay=41430:all=1[anvil];
[latch]atrim=17.08:18.045,asetpts=PTS-STARTPTS,asetrate=43000,aresample=48000,volume=.22,afade=t=in:d=0.13,afade=t=out:st=0.45:d=0.59,adelay=59770:all=1[clunk];
[wind]atrim=0.02:9.14,asetpts=PTS-STARTPTS,asetrate=40560,aresample=48000,volume=6.8,afade=t=in:d=1.5,afade=t=out:st=8.6:d=2,adelay=49270:all=1[deck];
[slip]atrim=13.83:15.57,asetpts=PTS-STARTPTS,asetrate=22900,aresample=48000,lowpass=f=760,volume=.9,afade=t=in:d=0.62,afade=t=out:st=2.4:d=1.23,adelay=73580:all=1[saddle];
[0:a][opening][hill][silk][roots][anvil][clunk][deck][saddle]amix=inputs=9:duration=first:normalize=0[out]" \
  -map '[out]' -ar 48000 -ac 2 -c:a pcm_f32le "$dest/film.wav"
