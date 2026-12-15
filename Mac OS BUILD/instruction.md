# Build & Run Instructions

## macOS / Linux

### Prerequisites
- **macOS**: Xcode Command Line Tools (`xcode-select --install`) for `clang++` and `make`.
- **Linux**: `g++`, `make`, `curl` (or `wget`), and X11/OpenGL development packages.

> You do **not** need to install `raylib` manually. If it isn't already installed on your system, `build.sh` will automatically download `raylib 5.5`, compile it, and cache it locally for future builds.

### Commands
Make the script executable (first time only) and run it from the project folder:

```bash
chmod +x build.sh
./build.sh
```

Other options:
```bash
./build.sh run    # Compile and launch CustomX Build
./build.sh test   # Compile and run tests (if tests/tests.cpp is present)
```

---

## Windows

### Prerequisites
- MinGW-w64 (`g++` in your `PATH`). The required `raylib` headers and library are already included in `libs/raylib/`.

### Commands
Run from Command Prompt in the project folder:

```bat
build.bat
```

Other options:
```bat
build.bat run     # Compile and launch "CustomX Build.exe"
build.bat test    # Compile and run "tests\CustomX Tests.exe"
```
