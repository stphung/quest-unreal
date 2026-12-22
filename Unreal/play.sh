#!/bin/bash
# Uncooked local playtest, using the installed macOS editor runtime.
set -euo pipefail
cd "$(dirname "$0")"
engine="${UE_ROOT:-/Users/Shared/Epic Games/UE_5.9}/Engine"
project="$PWD/Quest.uproject"
editor="$engine/Binaries/Mac/UnrealEditor.app/Contents/MacOS/UnrealEditor"
if [[ ! -x "$editor" ]]; then
    echo 'Set UE_ROOT to your UE_5.9 installation.' >&2
    exit 1
fi
cargo build --release --locked --manifest-path Bridge/Cargo.toml
"$engine/Build/BatchFiles/Mac/Build.sh" QuestEditor Mac Development \
    -Project="$project" -NoHotReloadFromIDE -WaitMutex
options=(-game -QuestRelease -nosplash -nop4 -windowed -ResX=1600 -ResY=900)
unset QUEST_UNREAL_SAVE QUEST_UNREAL_ROSTER QUEST_ACT2
export QUEST_DIR="$PWD/Saved/QuestProfiles" QUEST_BRIDGE_RELEASE=1
if [[ "${1:-}" == --check ]]; then
    options+=(-QuestCheck -RenderOffscreen -unattended -nosound -ForceRes)
    shift
elif [[ "${1:-}" == --journey ]]; then
    case "${2:-Pond}" in
        Pond|Return|Entrance|Escape|Trail|Room|Handoff) ;;
        *) echo 'Choose Pond, Return, Entrance, Escape, Trail, Room or Handoff.' >&2; exit 1 ;;
    esac
    python3 Tools/record.py --journey
    options+=("-QuestTake=${2:-Pond}" -QuestMotion -QuestReview -RenderOffscreen -unattended -nosound -ForceRes)
    shift
    if [[ $# -gt 0 ]]; then shift; fi
elif [[ "${1:-}" == --screenshots || "${1:-}" == --motion ]]; then
    python3 Tools/record.py
    if [[ "$1" == --motion ]]; then
        options+=(-QuestTake=Motion -QuestMotion)
    else
        options+=(-QuestTake=Act)
    fi
    options+=(-QuestReview -RenderOffscreen -unattended -nosound -ForceRes)
    shift
else
    export QUEST_UNREAL_SAVE=1 QUEST_UNREAL_ROSTER=1
fi
exec "$editor" "$project" "${options[@]}" "$@"
