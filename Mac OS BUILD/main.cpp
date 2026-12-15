#include "raylib.h"
#include "raymath.h"
#define RAYGUI_IMPLEMENTATION
#include "raygui.h"
#undef RAYGUI_IMPLEMENTATION // the ui headers include raygui.h again, for its declarations only
#include <string>
#include "globals.h"
#include "core/workbench.h"
#include "ui/screens.h"

using namespace std;

int gui () {
    // data/ and exports/ sit beside the exe, wherever the folder was copied to
    ChangeDirectory(GetApplicationDirectory());

    // make the window
    // resizable, the globals below are refreshed every frame and the whole app follows them
    SetConfigFlags(FLAG_WINDOW_RESIZABLE | FLAG_MSAA_4X_HINT | FLAG_VSYNC_HINT);
    InitWindow(SCREEN_WIDTH, SCREEN_HEIGHT, WINDOW_NAME); // set width, height and the app name
    SetWindowMinSize(MIN_WIDTH, MIN_HEIGHT); // the bars stop fitting below this
    SetTargetFPS(60); // set fps
    SetExitKey(KEY_NULL); // escape deselects, it does not quit

    Workbench* workbench = new Workbench(); // on the heap, the two history stacks are big
    ScreenStateMachine screens;
    screens.open();

    while (!WindowShouldClose()) // while the app is open
    {
        SCREEN_WIDTH  = GetScreenWidth();
        SCREEN_HEIGHT = GetScreenHeight();
        screens.update(*workbench);

        BeginDrawing();
        ClearBackground(screens.theme.background);
        screens.drawUI(*workbench);
        EndDrawing();
    }

    // free every mesh, texture and node before the window goes
    screens.close();
    delete workbench;
    CloseWindow();
    return LIVE_NODES;
}

int main () {

    return gui ();
}
