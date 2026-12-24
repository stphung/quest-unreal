#!/bin/bash
# Explicit local film build. Regular play and push checks never render the film.
set -euo pipefail
cd "$(dirname "$0")"
exec python3 -B render.py "$@"
