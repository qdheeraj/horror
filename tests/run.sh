#!/bin/sh
# Builds the game against the null GL layer with sanitizers on and plays it start to finish.
set -e
cd "$(dirname "$0")/.."
mkdir -p build
${CXX:-g++} -std=c++17 -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=undefined -o build/playthrough tests/playthrough.cpp src/platform/gl_null.cpp src/gfx/*.cpp src/game/*.cpp
ASAN_OPTIONS=detect_leaks=0 ./build/playthrough assets
