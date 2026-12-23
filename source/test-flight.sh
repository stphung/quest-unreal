#!/bin/zsh
set -eu
cd "${0:A:h}"
clang++ flight_check.mm -o flight_check -std=c++20 -fobjc-arc -fno-math-errno -O3 -framework Foundation -framework Metal -framework CoreText -framework CoreGraphics
./flight_check
