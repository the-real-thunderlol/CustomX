#!/usr/bin/env bash
set -euo pipefail

cd "$(dirname "$0")"

# Usage: ./build.sh          compile "CustomX Build" (and "tests/CustomX Tests" if tests/tests.cpp exists)
#        ./build.sh run      compile, then launch the app
#        ./build.sh test     compile, then run the console harness

RAYLIB_VERSION="5.5"
OS_RAW="$(uname -s)"
ARCH="$(uname -m)"

case "$OS_RAW" in
    Darwin)
        OS_NAME="macos"
        CXX="${CXX:-clang++}"
        JOBS="$(sysctl -n hw.ncpu 2>/dev/null || echo 4)"
        PLATFORM_LIBS=(-framework CoreVideo -framework IOKit -framework Cocoa -framework GLUT -framework OpenGL)
        ;;
    Linux)
        OS_NAME="linux"
        CXX="${CXX:-g++}"
        JOBS="$(nproc 2>/dev/null || echo 4)"
        PLATFORM_LIBS=(-lGL -lm -lpthread -ldl -lrt -lX11)
        ;;
    *)
        echo "Unsupported OS: $OS_RAW" >&2
        exit 1
        ;;
esac

if ! command -v "$CXX" >/dev/null 2>&1; then
    echo "Error: C++ compiler '$CXX' not found." >&2
    if [[ "$OS_NAME" == "macos" ]]; then
        echo "Install Xcode Command Line Tools with: xcode-select --install" >&2
    fi
    exit 1
fi

CXXFLAGS=(-std=c++17 -O2 -Wall -Wextra)
RAYLIB_CACHE_DIR="libs/raylib/lib/${OS_NAME}-${ARCH}"
RAYLIB_CACHE_LIB="${RAYLIB_CACHE_DIR}/libraylib.a"

RAYLIB_CFLAGS=(-isystem libs/raylib/include)
RAYLIB_LIBS=()

if [[ -f "$RAYLIB_CACHE_LIB" ]]; then
    RAYLIB_LIBS=("$RAYLIB_CACHE_LIB" "${PLATFORM_LIBS[@]}")
elif command -v pkg-config >/dev/null 2>&1 && pkg-config --exists raylib; then
    read -r -a RAYLIB_CFLAGS <<< "$(pkg-config --cflags raylib)"
    read -r -a RAYLIB_LIBS <<< "$(pkg-config --libs raylib)"
elif [[ "$OS_NAME" == "macos" && -d "/opt/homebrew/opt/raylib" ]]; then
    RAYLIB_CFLAGS=(-isystem /opt/homebrew/opt/raylib/include)
    RAYLIB_LIBS=(-L/opt/homebrew/opt/raylib/lib -lraylib "${PLATFORM_LIBS[@]}")
elif [[ "$OS_NAME" == "macos" && -d "/usr/local/opt/raylib" ]]; then
    RAYLIB_CFLAGS=(-isystem /usr/local/opt/raylib/include)
    RAYLIB_LIBS=(-L/usr/local/opt/raylib/lib -lraylib "${PLATFORM_LIBS[@]}")
else
    if ! command -v make >/dev/null 2>&1; then
        echo "Error: 'make' not found (needed to build raylib ${RAYLIB_VERSION})." >&2
        if [[ "$OS_NAME" == "macos" ]]; then
            echo "Install Xcode Command Line Tools with: xcode-select --install" >&2
        fi
        exit 1
    fi

    echo "Native raylib not found. Downloading and building raylib ${RAYLIB_VERSION} for ${OS_NAME}-${ARCH}..."
    TMP_DIR="$(mktemp -d)"
    trap 'rm -rf "$TMP_DIR"' EXIT

    RAYLIB_TARBALL="$TMP_DIR/raylib-${RAYLIB_VERSION}.tar.gz"
    RAYLIB_URL="https://github.com/raysan5/raylib/archive/refs/tags/${RAYLIB_VERSION}.tar.gz"

    if command -v curl >/dev/null 2>&1; then
        curl -fsSL "$RAYLIB_URL" -o "$RAYLIB_TARBALL"
    elif command -v wget >/dev/null 2>&1; then
        wget -qO "$RAYLIB_TARBALL" "$RAYLIB_URL"
    else
        echo "Error: neither curl nor wget is available to download raylib." >&2
        exit 1
    fi

    tar -xzf "$RAYLIB_TARBALL" -C "$TMP_DIR"
    make -C "$TMP_DIR/raylib-${RAYLIB_VERSION}/src" PLATFORM=PLATFORM_DESKTOP -j"$JOBS"

    mkdir -p "$RAYLIB_CACHE_DIR"
    cp "$TMP_DIR/raylib-${RAYLIB_VERSION}/src/libraylib.a" "$RAYLIB_CACHE_LIB"
    echo "Cached raylib at ${RAYLIB_CACHE_LIB}"

    RAYLIB_LIBS=("$RAYLIB_CACHE_LIB" "${PLATFORM_LIBS[@]}")
fi

INCLUDES=(-I. "${RAYLIB_CFLAGS[@]}" -isystem libs/raygui)

# the app: presentation, core and storage in one translation unit
if ! "$CXX" "${CXXFLAGS[@]}" "${INCLUDES[@]}" main.cpp -o "CustomX Build" "${RAYLIB_LIBS[@]}"; then
    echo "Build failed: CustomX Build" >&2
    exit 1
fi

# the console harness, everything test-only lives in tests/: core and storage only, no raylib
BUILT_TESTS=0
if [[ -f "tests/tests.cpp" ]]; then
    if ! "$CXX" "${CXXFLAGS[@]}" -I. tests/tests.cpp -o "tests/CustomX Tests"; then
        echo "Build failed: tests/CustomX Tests" >&2
        exit 1
    fi
    BUILT_TESTS=1
fi

if [[ "$BUILT_TESTS" -eq 1 ]]; then
    echo "Built CustomX Build and tests/CustomX Tests"
else
    echo "Built CustomX Build (tests/tests.cpp not found, skipped tests)"
fi

ARG="$(printf '%s' "${1:-}" | tr '[:upper:]' '[:lower:]')"
if [[ "$ARG" == "run" ]]; then
    "./CustomX Build"
elif [[ "$ARG" == "test" ]]; then
    if [[ "$BUILT_TESTS" -ne 1 ]]; then
        echo "Error: tests/tests.cpp not found." >&2
        exit 1
    fi
    "./tests/CustomX Tests"
fi
