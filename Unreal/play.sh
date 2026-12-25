#!/bin/bash
# Uncooked local playtest, using the installed macOS editor runtime.
set -euo pipefail
# Preserve the terminal's own save directory even when reviewing a separate
# export. Resolve relative paths before changing to the Unreal project.
quest_cli_path() {
    local path="$1"
    if [[ -z "${path//[[:space:]]/}" ]]; then path="$HOME/.quest"; fi
    if [[ "$path" != /* ]]; then path="$PWD/$path"; fi
    printf '%s' "$path"
}
QUEST_TERMINAL_ROOT="$(quest_cli_path "${QUEST_DIR:-}")"
QUEST_CLI_DIR="$(quest_cli_path "${QUEST_CLI_DIR:-$QUEST_TERMINAL_ROOT}")"
export QUEST_TERMINAL_ROOT QUEST_CLI_DIR
unset QUEST_IMPORT_REVIEW QUEST_IMPORT_SOURCE QUEST_CLOUD
quality=auto
while [[ $# -gt 0 ]]; do
    case "$1" in
        --native|--smooth) quality="$1"; shift ;;
        --import-cli)
            export QUEST_IMPORT_REVIEW=1
            shift
            if [[ $# -gt 0 && "$1" != -* ]]; then
                QUEST_IMPORT_SOURCE="$(quest_cli_path "$1")"
                export QUEST_IMPORT_SOURCE
                shift
            fi ;;
        *) break ;;
    esac
done
# Only an ordinary game opens the personal heroes. A misspelled or misplaced
# command must never become one, so stop before building anything.
case "${1:-}" in
    --build|--check|--debug|--journey|--screenshots|--motion|--departure|--departure-parts) ;;
    *)
        for option in "$@"; do
            case "$option" in
                --*|-Quest*)
                    echo "Unknown option $option. To play: [--native|--smooth] [--import-cli [PATH]]" >&2
                    echo 'To build or review, begin with one of: --build --check --debug --screenshots' >&2
                    echo '--motion --journey [SCENE] --departure --departure-parts' >&2
                    exit 2 ;;
            esac
        done ;;
esac
cd "$(dirname "$0")"
engine="${UE_ROOT:-/Users/Shared/Epic Games/UE_5.9}/Engine"
project="$PWD/Quest.uproject"
editor="$engine/Binaries/Mac/UnrealEditor.app/Contents/MacOS/UnrealEditor"
if [[ ! -x "$editor" ]]; then
    echo 'Set UE_ROOT to your UE_5.9 installation.' >&2
    exit 1
fi
rules=
# The playtest tools are compiled only for --debug, into a folder that nothing
# else reads. An ordinary game and a release never contain them.
library=(--target-dir "$PWD/Bridge/target")
if [[ "${1:-}" == --debug ]]; then
    library=(--features playtest --target-dir "$PWD/Bridge/target/playtest")
fi
# The standalone screening and wardrobe export never load a game or save.
case "${1:-}" in
    --departure)
        film=Quest-Departure-07.mp4
        if [[ ! -f "../Cinematics/Departure-07/$film" && ! -f "Content/Movies/$film" &&
              " $* " != *" -QuestDepartureFile="* ]]; then
            echo 'Film missing. Run bash Cinematics/Departure-07/render.sh from the repository root first.' >&2
            exit 1
        fi ;;
    --departure-parts) ;;
    *)
        if [[ ! -f ../QuestCore/src/lib.rs ]]; then
            echo 'QuestCore is missing. From the quest-unreal repository root, run git submodule update --init QuestCore.' >&2
            exit 1
        fi
        # QuestSession loads this precise path even if Cargo has a global target-dir.
        # The game does not link it, so both compile at once.
        cargo build --release --locked --manifest-path Bridge/Cargo.toml "${library[@]}" &
        rules=$! ;;
esac
"$engine/Build/BatchFiles/Mac/Build.sh" QuestEditor Mac Development \
    -Project="$project" -NoHotReloadFromIDE -WaitMutex
if [[ -n "$rules" ]]; then wait "$rules"; fi
case "${1:-}" in
    --departure-parts)
        exec "$editor" "$project" -game -QuestDepartureParts -nullrhi -unattended -nosplash -nosound -nop4 ;;
    --departure)
        shift
        exec "$editor" "$project" -game -QuestDeparture -nosplash -nop4 -windowed -ResX=1600 -ResY=900 "$@" ;;
esac
python3 -B Tools/build_art.py
if [[ "${1:-}" == "--build" ]]; then
    exit 0
fi
options=(-game -QuestRelease -nosplash -nop4)
# An ordinary game keeps the settings that the player chose in its menu.
settings=Saved/Config/MacEditor/GameUserSettings.ini
case "${1:-}" in
    --check|--journey|--screenshots|--motion) playing= ;;
    *) playing=1 ;;
esac
if [[ -z "$playing" ]] || ! grep -qsF '[Quest.Preferences]' "$settings"; then
    options+=(-windowed -ResX=1600 -ResY=900)
fi
# Keep full detail for stills and recorded motion unless explicitly overridden.
if [[ -n "$playing" ]]; then
    # An explicit choice holds for this launch only.
    case "$quality" in
        --smooth) options+=(-QuestQuality=Smooth) ;;
        --native) options+=(-QuestQuality=Native) ;;
    esac
elif [[ "$quality" == auto ]]; then
    case "${1:-}" in
        --screenshots|--motion|--journey) quality=--native ;;
        *) quality=--smooth ;;
    esac
fi
if [[ -z "$playing" && "$quality" == --smooth ]]; then
    options+=("-ExecCmds=$(<Config/Smooth.txt)")
fi
unset QUEST_UNREAL_SAVE QUEST_UNREAL_ROSTER QUEST_PERSONAL_SAVE QUEST_ACT2 QUEST_DEBUG
export QUEST_DIR="$PWD/Saved/QuestProfiles" QUEST_BRIDGE_RELEASE=1
if [[ "${1:-}" == --check ]]; then
    options+=(-QuestCheck -RenderOffscreen -unattended -nosound -ForceRes -stdout -FullStdOutLogOutput)
    shift
    # The Mac editor exits with 0 even when the session fails, so read its log.
    mkdir -p Saved/Checks
    # Other programs often hold the editor's default port, 8000. A busy port
    # is an error in the log, so it would fail the check.
    "$editor" "$project" "${options[@]}" "$@" -ModelContextProtocolPort=8064 2>&1 | tee Saved/Checks/play.log
    exec python3 -B Tools/editor_log.py Saved/Checks/play.log 'Quest live session reached'
elif [[ "${1:-}" == --debug ]]; then
    shift
    # Heroes made for testing live apart from the personal ones, and the
    # library refuses to open the tools on any others.
    account="${QUEST_PLAYTEST:-Debug}"
    if [[ ! "$account" =~ ^[A-Za-z0-9_-]+$ ]]; then
        echo 'Name QUEST_PLAYTEST with letters, digits, - and _ only.' >&2
        exit 1
    fi
    export QUEST_DIR="$PWD/Saved/Playtests/$account/Saved/QuestProfiles"
    export QUEST_UNREAL_SAVE=1 QUEST_UNREAL_ROSTER=1 QUEST_DEBUG=1
    # A test has no business with the terminal's heroes unless it asks for them.
    if [[ -z "${QUEST_IMPORT_REVIEW:-}" ]]; then
        export QUEST_CLI_DIR="$PWD/Saved/Playtests/$account/Terminal"
    fi
    mkdir -p "$QUEST_DIR"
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
    export QUEST_UNREAL_SAVE=1 QUEST_UNREAL_ROSTER=1 QUEST_PERSONAL_SAVE=1
fi
exec "$editor" "$project" "${options[@]}" "$@"
