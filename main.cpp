#include "raylib.h"
#include "raymath.h"
#define RAYGUI_IMPLEMENTATION
#include "raygui.h"
#include "sqlite3.h"
#include <iostream>
#include <string>
#include "globals.h"
#include "gun.h"

using namespace std;

int gui () {
    // make the window
    // resolution is hardcoded, if resized, whole app will follow this, need to update later
    InitWindow(SCREEN_WIDTH, SCREEN_HEIGHT, WINDOW_NAME); // set width, height and the app name
    SetTargetFPS(60); // set fps
    
    Gun gun = build_gun();

    while (!WindowShouldClose()) // while the app is open
    {
        BeginDrawing();
        ClearBackground(BLACK);
        Draw_Gun(gun);
        EndDrawing();
    }
    
    CloseWindow();
    return 0;
}

int main () {
    
    gui ();
}