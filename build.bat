@echo off
setlocal enabledelayedexpansion
cd /d "%~dp0"

rem Usage: build.bat          compile every .cpp under this folder into gunsmith.exe
rem        build.bat run      compile, then launch gunsmith.exe

set "OUT=CustomX Build.exe"
set "CXXFLAGS=-std=c++17 -O2 -Wall -Wextra"
set "INCLUDES=-I. -isystem libs\raylib\include -isystem libs\raygui -isystem libs\sqlite"
set "LIBS=-Llibs\raylib\lib -Llibs\sqlite -lraylib -lsqlite3 -lopengl32 -lgdi32 -lwinmm -static"

set "SRC="
for /r %%f in (*.cpp) do set "SRC=!SRC! "%%f""

if not defined SRC (
    echo No .cpp files found.
    exit /b 1
)

g++ %CXXFLAGS% %INCLUDES% !SRC! -o "%OUT%" %LIBS%
if errorlevel 1 (
    echo Build failed.
    exit /b 1
)

echo Built %OUT%
if /i "%~1"=="run" "%OUT%"


rem run the app
"CustomX Build.exe"
