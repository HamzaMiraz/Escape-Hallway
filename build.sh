#!/bin/sh
# Builds Escape Hallway on Linux / macOS. Usage: ./build.sh
cd "$(dirname "$0")" || exit 1
CXX="${CXX:-g++}"

echo "Building Escape Hallway with $CXX ..."
if "$CXX" -std=c++17 -Wall -Wextra -O2 src/*.cpp -o EscapeHallway; then
    echo "Build OK: run ./EscapeHallway"
else
    echo "Build FAILED."
    exit 1
fi
