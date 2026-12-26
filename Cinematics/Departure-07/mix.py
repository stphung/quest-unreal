"""Build the film's soundtrack: cut 06's score and recordings, then this film's own effects.

The scripts of cut 06 stay as they were, and their shell is not on every computer.
So this reads the FFmpeg command inside each one and runs it.
"""
from pathlib import Path
import shlex
import subprocess
import sys

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parents[1] / "Unreal/Tools"))
import host  # Makes Windows read these files as UTF-8.

ORIGINAL = HERE.parent / "Departure-06/source"
# Ridge.opus is a separate recording of field, fabric, fibre and hull effects.
EFFECTS = """
[1:a]asplit=8[air][leaves][loom][bind][weight][latch][wind][slip];
[air]atrim=0:9.8,asetrate=38400,aresample=48000,volume=8.1,afade=t=in:d=1.15,afade=t=out:st=9:d=3[opening];
[leaves]atrim=0.3:9.7,asetpts=PTS-STARTPTS,pan=stereo|c0=c1|c1=c0,volume=6.2,afade=t=in:d=2.82,afade=t=out:st=7.5:d=1.82,adelay=9020:all=1[hill];
[loom]atrim=10.1:13.8,asetpts=PTS-STARTPTS,asetrate=35520,aresample=48000,volume=14,afade=t=in:d=0.5,afade=t=out:st=4.15:d=0.75,adelay=22470:all=1[silk];
[bind]atrim=13.83:15.33,asetpts=PTS-STARTPTS,asetrate=28900,aresample=48000,lowpass=f=1100,volume=.77,afade=t=in:d=0.29,afade=t=out:st=1.61:d=0.83,adelay=36460:all=1[roots];
[weight]atrim=16.99:22.86,asetpts=PTS-STARTPTS,volume=.44,afade=t=in:d=0.21,afade=t=out:st=4.5:d=1.21,adelay=41430:all=1[anvil];
[latch]atrim=17.08:18.045,asetpts=PTS-STARTPTS,asetrate=43000,aresample=48000,volume=.22,afade=t=in:d=0.13,afade=t=out:st=0.45:d=0.59,adelay=59770:all=1[clunk];
[wind]atrim=0.02:9.14,asetpts=PTS-STARTPTS,asetrate=40560,aresample=48000,volume=6.8,afade=t=in:d=1.5,afade=t=out:st=8.6:d=2,adelay=49270:all=1[deck];
[slip]atrim=13.83:15.57,asetpts=PTS-STARTPTS,asetrate=22900,aresample=48000,lowpass=f=760,volume=.9,afade=t=in:d=0.62,afade=t=out:st=2.4:d=1.23,adelay=73580:all=1[saddle];
[0:a][opening][hill][silk][roots][anvil][clunk][deck][saddle]amix=inputs=9:duration=first:normalize=0[out]"""


def original(script, **places):
    """The FFmpeg command in one of cut 06's scripts, with its shell variables and recordings filled in."""
    text = (ORIGINAL / script).read_text(encoding="utf-8").replace("\\\n", " ")  # Join continued lines.
    words = shlex.split(text, comments=True)
    if words.count("ffmpeg") != 1:
        raise SystemExit(f"Expected one FFmpeg command in {ORIGINAL / script}")
    command = []
    for word in words[words.index("ffmpeg"):]:
        for name, place in places.items():
            word = word.replace("$" + name, str(place))
        if word.startswith("music-"):
            word, = map(str, ORIGINAL.glob(word))
        if "$" in word:
            raise SystemExit(f"{ORIGINAL / script} uses {word}, which this does not know")
        command.append(word)
    return command


def build(folder):
    """Write score.wav, mix.wav and film.wav in this folder. Both movies start from film.wav."""
    folder = Path(folder).resolve()
    folder.mkdir(parents=True, exist_ok=True)
    film = folder / "film.wav"
    for command in (original("score.sh", output=folder / "score.wav"), original("mix.sh", dir=folder),
                    ["ffmpeg", "-nostdin", "-v", "error", "-y", "-i", folder / "mix.wav", "-i", HERE / "Ridge.opus",
                     "-filter_complex", EFFECTS, "-map", "[out]", "-ar", "48000", "-ac", "2", "-c:a", "pcm_f32le", film]):
        subprocess.run([str(word) for word in command], check=True)
    return film


if __name__ == "__main__":
    print(build(sys.argv[1] if len(sys.argv) > 1 else HERE / "cache"))
