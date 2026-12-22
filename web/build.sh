#!/bin/sh
# Builds the browser build: web/game.wasm from the same C++ as Android, plus the asset manifest
# the page preloads. Needs zig (pip install ziglang) on PATH or importable by python3.
set -e
cd "$(dirname "$0")/.."

if command -v zig >/dev/null 2>&1; then
    ZIG=zig
else
    ZIG=$(${PYTHON:-python3} -c 'import ziglang, os; print(os.path.join(os.path.dirname(ziglang.__file__), "zig"))')
fi

"$ZIG" c++ -target wasm32-wasi -O2 -fno-exceptions -fno-rtti -std=c++17 -o web/game.wasm \
    src/platform/wasm_api.cpp \
    src/gfx/mesh.cpp src/gfx/renderer.cpp \
    src/game/character.cpp src/game/train.cpp src/game/audio.cpp \
    src/game/game.cpp src/game/story.cpp src/game/view.cpp \
    -Wl,--initial-memory=67108864

# every file the game may ask for, so the page can fetch them all before the first frame
(cd assets && find . -type f | sed 's|^\./||' | sort) > web/manifest.txt

echo "web/game.wasm: $(wc -c < web/game.wasm) bytes, $(wc -l < web/manifest.txt) assets"
