#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")"
mkdir -p cache
target=${1:-film}
case "$target" in film|check) ;; *) exit 2 ;; esac
xcrun clang++ "$target.mm" -o "cache/$target" -std=c++20 -fobjc-arc -fno-math-errno -O3 \
 -framework Foundation -framework Metal -framework CoreText -framework CoreGraphics
