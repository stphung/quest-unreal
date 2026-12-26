#!/bin/bash
# Play or review Quest on a Mac, or in Git Bash. Tools/play.py has the steps.
exec python3 -B "$(dirname "$0")/Tools/play.py" "$@"
