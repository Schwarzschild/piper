#!/bin/sh
set -eu
cd "$(dirname "$0")"
if [ "$(uname -s)" = Darwin ] && command -v brew >/dev/null; then
    export CMAKE_PREFIX_PATH="$(brew --prefix)${CMAKE_PREFIX_PATH:+:$CMAKE_PREFIX_PATH}"
fi
if ! command -v cmake >/dev/null; then
    echo "CMake is required. On macOS, run brew install cmake cairo sdl3" >&2
    exit 1
fi
build="build/$(uname -s)-$(uname -m)"
cmake -S . -B "$build" -DCMAKE_BUILD_TYPE=Release -DPIPER_HEADLESS_ONLY=OFF >&2
cmake --build "$build" --parallel >&2
exec "$build/piper" "$@"
