#!/bin/zsh
# Keep the music at its existing gain. Add only the launch effects.
set -euo pipefail
dir=${1:a}
cd "${0:A:h}"
zsh score.sh "$dir/score.wav"
ffmpeg -nostdin -v error -y -i "$dir/score.wav" -i music-12s-*.wav -i music-18s-*.wav -filter_complex "
 [1:a]volume='if(lt(t,3.8),0.68,if(lt(t,8.5),0.54,2.4))':eval=frame,adelay=55580:all=1[locks];
 [2:a]asplit=2[pre][fire];
 [pre]atrim=end=10.45,volume=0.19,afade=t=out:st=9.55:d=0.7,adelay=66970:all=1[flywheel];
 [fire]atrim=start=10.45,asetpts=PTS-STARTPTS,volume=0.32,afade=t=out:st=1.2:d=5.7,adelay=77440:all=1[exhaust];
 [0:a][locks][flywheel][exhaust]amix=inputs=4:duration=first:normalize=0[out]" -map '[out]' -ac 2 -ar 48000 -c:a pcm_f32le "$dir/mix.wav"
