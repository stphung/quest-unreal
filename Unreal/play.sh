#!/bin/bash
# Play or review Quest on a Mac, or in Git Bash. Tools/play.py has the steps.
root=${0%/*}
if [ "$root" = "$0" ]; then root=.; fi
if [ "$#" = 1 ] && [ "$1" = --build ] && [ -f "$root/Saved/SourceBuild/launcher.stamp" ]; then
    exec python3 -BS "$root/Tools/build_status.py" "$@"
fi
exec python3 -B "$root/Tools/play.py" "$@"
