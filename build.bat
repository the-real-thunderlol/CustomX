@echo off
setlocal enabledelayedexpansion
cd /d "%~dp0"

rem Usage: build.bat          compile "CustomX Build.exe" and "tests\CustomX Tests.exe"
rem        build.bat run      compile, then launch the app
rem        build.bat test     compile, then run the console harness

set "CXXFLAGS=-std=c++17 -O2 -Wall -Wextra"
set "INCLUDES=-I. -isystem libs\raylib\include -isystem libs\raygui"
set "LIBS=-Llibs\raylib\lib -lraylib -lopengl32 -lgdi32 -lwinmm -static"

rem the app: presentation, core and storage in one translation unit
g++ %CXXFLAGS% %INCLUDES% main.cpp -o "CustomX Build.exe" %LIBS%
if errorlevel 1 (
    echo Build failed: CustomX Build.exe
    exit /b 1
)

rem the console harness, everything test-only lives in tests\: core and storage only, no raylib
g++ %CXXFLAGS% -I. tests\tests.cpp -o "tests\CustomX Tests.exe" -static
if errorlevel 1 (
    echo Build failed: CustomX Tests.exe
    exit /b 1
)

echo Built CustomX Build.exe and tests\CustomX Tests.exe
if /i "%~1"=="run" "%~dp0CustomX Build.exe"
if /i "%~1"=="test" "%~dp0tests\CustomX Tests.exe"
