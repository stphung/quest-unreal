#!/bin/zsh
set -eu
clang++ film.mm -o film -std=c++20 -fobjc-arc -fno-math-errno -O3 -framework Foundation -framework Metal -framework CoreText -framework CoreGraphics
