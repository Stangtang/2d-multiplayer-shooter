#include <cstdlib>

#include "inc/networking.h"
#include "inc/resource_dir.h"  // for SearchAndSetResourceDir()
#include "raylib.h"

int main() {
    if (!InitializeENet()) {
        TraceLog(LOG_INFO, errorMessages::enetInitializationFailed);
    }

    SetConfigFlags(FLAG_VSYNC_HINT | FLAG_WINDOW_HIGHDPI);  // tell window to use vsync and work on high DPI displays

    // Create the window and OpenGL context
    InitWindow(800, 600, "Hello Raylib");
    atexit(CloseWindow);

    SearchAndSetResourceDir("resources");  // find the resources folder and set it as the current working directory so we can load from it

    while (!WindowShouldClose()) {  // run loop until user presses ESCAPE or Close button on the window
        BeginDrawing();

        ClearBackground(BLACK);

        DrawText("Hello Raylib", 200, 200, 20, WHITE);

        EndDrawing();
    }

    std::exit(EXIT_SUCCESS);
}