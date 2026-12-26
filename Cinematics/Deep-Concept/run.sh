#!/bin/bash
# Render one shot. ./run.sh muster          the whole shot
#                 FRAMES=0,90 ./run.sh muster   chosen frames
set -euo pipefail
cd "$(dirname "$0")"
blender="$(cd ../../Unreal/Tools && python3 -B -c 'import host; print(host.BLENDER)')"
# A fresh worktree has no built art. Borrow it from the main checkout, read-only.
art=../../Unreal/Saved/SourceBuild/Art/Sculpt
[ -f "$art/Bestiary.blend" ] || art="$(dirname "$(git rev-parse --path-format=absolute --git-common-dir)")/Unreal/Saved/SourceBuild/Art/Sculpt"
export QUEST_ART="${QUEST_ART:-$art}"
"$blender" -b --factory-startup --python-exit-code 1 -P "shots/$1.py" 2>&1 \
  | grep -E "SHOT|Error|error|Traceback|line [0-9]+" | sort | uniq -c | sort -rn | head -${LINES_OUT:-12}
