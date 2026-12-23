#!/bin/zsh
# Render the music bed only. All the source material is from the cut 05 score.
set -euo pipefail
output=${1:?Usage: zsh score.sh output.wav}
output=${output:a}
cd "${0:A:h}"

# Keep the original edit through its rest at 52s. The Farewell cello comes
# back as the hero looks home. The Forge strike at 41.69 becomes the lever
# lock at 60.00, with a quieter fragment of the Loom over the mechanism.
# The outgoing and returning rests overlap for 0.8s. From 70s onward the
# score is the original 52–84s, including the impact at ignition.
ffmpeg -nostdin -v error -y -i music-72s-9b34e0dffd93.wav -filter_complex "
[0:a]asplit=2[slow][rest];
[slow]atrim=end=22.64,atempo=0.6470588235,apad,atrim=duration=34.6[s];
[rest]atrim=start=21.95,asetpts=PTS-STARTPTS[r];
[s][r]acrossfade=d=0.65,volume='if(lt(t,34.15),9,if(lt(t,35),1+(35-t)*9.41,if(lt(t,52),1.20,1)))':eval=frame,afade=t=out:st=79.8:d=2.2,apad,atrim=duration=84[original];
[original]asplit=5[main][cello][forge][loom][flight];
[main]atrim=end=52.4[a];
[cello]atrim=end=7.85,volume=0.86[b];
[forge]atrim=start=40.33:end=51.69,asetpts=PTS-STARTPTS,treble=g=-6:f=2900,volume=0.58[c];
[loom]atrim=start=19.15:end=30.51,asetpts=PTS-STARTPTS,afade=t=in:d=2.6,afade=t=out:st=7.8:d=3.56,volume=0.225[l];
[c][l]amix=inputs=2:duration=first:normalize=0[d];
[flight]atrim=start=51.2,asetpts=PTS-STARTPTS[e];
[a][b]acrossfade=d=0.4:c1=qsin:c2=qsin[ab];
[ab][d]acrossfade=d=1.21:c1=qsin:c2=qsin[abd];
[abd][e]acrossfade=d=0.8:c1=qsin:c2=qsin[score]" \
 -map '[score]' -ar 48000 -ac 2 -c:a pcm_f32le "$output"
