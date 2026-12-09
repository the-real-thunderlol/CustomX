#include "raylib.h"
#include "raymath.h"

#define RAYGUI_IMPLEMENTATION
#include "raygui.h"

#include "sqlite3.h"

#include <iostream>

using namespace std;


int gui () {
    // make the window
    InitWindow(800,450, "CustomX.exe"); // set width, height and the app name
    SetTargetFPS(60); // set fps

    while (!WindowShouldClose()) // while the app is open
    {
        BeginDrawing();
        ClearBackground(BLACK);
        EndDrawing();
    }
    
    CloseWindow();
    return 0;
}

int main () {
    gui ();
}