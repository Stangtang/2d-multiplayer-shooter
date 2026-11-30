#include "inc/networking.h"
#include "inc/resource_dir.h"
#include "raylib.h"

int main() {
    if (!InitializeENet()) {
        TraceLog(LOG_INFO, errorMessages::enetInitializationFailed);
    }

    // Tell the window to use vsync and work on high DPI displays
    SetConfigFlags(FLAG_VSYNC_HINT | FLAG_WINDOW_HIGHDPI);

    // Create the window and OpenGL context
    InitWindow(800, 600, "Hello Raylib");

    // Utility function from resource_dir.h to find the resources folder and set
    // it as the current working directory so we can load from it
    SearchAndSetResourceDir("resources");

    // game loop
    while (!WindowShouldClose()) {  // run the loop until the user presses ESCAPE or presses the Close button on the window
        // drawing
        BeginDrawing();

        // Setup the back buffer for drawing (clear color and depth buffers)
        ClearBackground(BLACK);

        // draw some text using the default font
        DrawText("Hello Raylib", 200, 200, 20, WHITE);

        // end the frame and get ready for the next one  (display frame, poll input, etc...)
        EndDrawing();
    }

    CloseWindow();
    return 0;
}