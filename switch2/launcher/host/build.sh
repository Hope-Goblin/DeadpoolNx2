#!/bin/sh
# The launcher on a PC, for its pictures and its install (host.cpp): host/build.sh <program>
set -e
cd "$(dirname "$0")/.."
g++ -std=c++20 -O2 -Wall -Wextra -DDP_VERSION='"test"' -Ihost -I. -Wa,-I. main.cpp canvas.cpp scenery.cpp disc.cpp host/host.cpp fonts.S -o "$1"
