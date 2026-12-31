#!/bin/sh
set -eu

tools_dir=$(cd "$(dirname "$0")" && pwd)
if [ "$(uname -s)" = Darwin ] && ! xcrun --find clang++ >/dev/null 2>&1; then
    echo "Install Apple's command line tools with xcode-select --install and try again." >&2
    exit 1
fi
prefix=${SDL3_PREFIX:-}
if [ -z "$prefix" ] && command -v brew >/dev/null; then
    prefix=$(brew --prefix sdl3 2>/dev/null || true)
fi
if [ -z "$prefix" ] || [ ! -f "$prefix/include/SDL3/SDL.h" ]; then
    echo "SDL3 is missing. Run brew install sdl3 or set SDL3_PREFIX to your SDL3 installation." >&2
    exit 1
fi

build=$(mktemp -d "${TMPDIR:-/tmp}/piper-joystick.XXXXXX")
trap 'rm -f "$build/joystick"; rmdir "$build"' EXIT
"${CXX:-c++}" -std=c++20 -Wall -Wextra -O2 "$tools_dir/joystick.cpp" \
    -I"$prefix/include" -L"$prefix/lib" -Wl,-rpath,"$prefix/lib" -lSDL3 -o "$build/joystick"
"$build/joystick"
