#!/bin/bash
# Sculpt the warband.
set -euo pipefail
cd "$(dirname "$0")"
blender="$(cd ../../Unreal/Tools && python3 -B -c 'import host; print(host.BLENDER)')"
mkdir -p cache
"$blender" -b --factory-startup --python-exit-code 1 -P warband.py -- cache/Warband.blend 2>&1 | grep -E "vertices|Error|error|Traceback|line [0-9]+"
