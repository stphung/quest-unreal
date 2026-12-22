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
cargo build --locked --manifest-path Bridge/Cargo.toml
"$engine/Build/BatchFiles/Mac/Build.sh" QuestEditor Mac Development \
    -Project="$project" -NoHotReloadFromIDE -WaitMutex
options=(-game -nosplash -nop4 -windowed -ResX=1600 -ResY=900)
if [[ "${1:-}" == --screenshots ]]; then
    options+=(-QuestReview -RenderOffscreen -unattended -nosound -ForceRes)
    shift
fi
exec "$editor" "$project" "${options[@]}" "$@"
