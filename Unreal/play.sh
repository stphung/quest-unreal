#!/bin/bash
# Play or review Quest on a Mac, or in Git Bash. Tools/play.py has the steps.
# Git Bash keeps backslashes when a Windows process passes the script path.
script=$0
if [[ $OSTYPE == msys* || $OSTYPE == cygwin* ]]; then script=${script//\\//}; fi
root=${script%/*}
if [ "$root" = "$script" ]; then root=.; fi
if [[ $OSTYPE == darwin* && $# == 1 && $1 == --build && -f "$root/Saved/SourceBuild/launcher.stamp" ]]; then
    exec python3 -BS "$root/Tools/build_status.py" "$@"
fi
exec python3 -B "$root/Tools/play.py" "$@"
