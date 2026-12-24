#!/bin/bash
# The first cockpit shot is an IDR frame. Copy the final act without recompression.
set -euo pipefail
cd "$(dirname "$0")"
name=Departure-Takeoff.mp4
if [[ -e "$name" || -L "$name" ]]; then
    echo "Preserving $name. Move it aside to create a new excerpt." >&2
    exit 1
fi
input=Quest-Departure-07.mp4
if [[ ! -s "$input" ]]; then
    echo "Build the game edition with render.sh first." >&2
    exit 1
fi
mkdir -p cache
output=$(mktemp cache/takeoff.XXXXXXXX)
trap 'unlink "$output"' EXIT
ffmpeg -nostdin -v error -xerror -y -ss 55 -i "$input" -map 0:v:0 -map 0:a:0 \
    -map_chapters -1 -map_metadata -1 -metadata title="The Vessel’s departure · Ignition" \
    -c copy -movflags +faststart -f mp4 "$output"
python3 -B - "$output" <<'PY'
import json, subprocess, sys
raw = subprocess.check_output(["ffprobe", "-v", "error", "-show_streams", "-of", "json", sys.argv[1]])
video, audio = json.loads(raw)["streams"]
if (int(video["nb_frames"]) != 1128 or audio["channels"] != 2
        or any(abs(float(s["start_time"])) > .001 or abs(float(s["duration"])-47) > .001
               for s in (video, audio))):
    raise SystemExit("Check the edit and keyframe at 0:55 before publishing.")
PY
ln "$output" "$name"
echo "$PWD/$name"
