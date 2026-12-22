#!/bin/bash
# macOS counterpart of build.bat
#
# Usage: ./build.sh          compile "CustomX Build" and "tests/CustomX Tests"
#        ./build.sh run      compile, then launch the app
#        ./build.sh test     compile, then run the console harness
cd "$(dirname "$0")" || exit 1

if [ "$(uname -s)" != "Darwin" ]; then
    echo "build.sh is for macOS, use build.bat on Windows"
    exit 1
fi

# contraction off: arm64 would fuse multiply-adds, and the same seed could then roll a different gun than on Windows
CXXFLAGS=(-std=c++17 -O2 -Wall -Wextra -ffp-contract=off)
# one file for Apple Silicon and Intel, macOS 11 or newer, so the built app opens on other Macs too
CXXFLAGS+=(-arch arm64 -arch x86_64 -mmacosx-version-min=11.0)
INCLUDES=(-I. -isystem libs/raylib/include -isystem libs/raygui)
LIBS=(libs/raylib/lib/macos/libraylib.a -framework Cocoa -framework IOKit -framework CoreVideo -framework OpenGL)

# the app: presentation, core and storage in one translation unit
if ! clang++ "${CXXFLAGS[@]}" "${INCLUDES[@]}" main.cpp -o "CustomX Build" "${LIBS[@]}"; then
    echo "Build failed: CustomX Build"
    exit 1
fi
echo "Built CustomX Build"

# the console harness: core and storage only, no raylib
if [ -f tests/tests.cpp ]; then
    if ! clang++ "${CXXFLAGS[@]}" -I. tests/tests.cpp -o "tests/CustomX Tests"; then
        echo "Build failed: CustomX Tests"
        exit 1
    fi
    echo "Built tests/CustomX Tests"
else
    echo "Skipped CustomX Tests: tests/tests.cpp not found"
    if [ "$1" = "test" ]; then exit 1; fi
fi

if [ "$1" = "run" ];  then exec "./CustomX Build"; fi
if [ "$1" = "test" ]; then exec "./tests/CustomX Tests"; fi
exit 0
