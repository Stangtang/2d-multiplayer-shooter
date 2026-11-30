#include <cstdlib>

#include "inc/graphics.h"
#include "inc/networking.h"
#include "inc/resource_dir.h"  // for SearchAndSetResourceDir()
#include "raylib.h"

int main() {
    if (!InitializeENet()) {
        TraceLog(LOG_INFO, errorMessages::enetInitializationFailed);
    }

    InitializeRaylib();

    while (!WindowShouldClose()) {  // run loop until user presses ESCAPE or Close button on the window
        BeginDrawing();

        ClearBackground(BLACK);

        DrawText("Hello Raylib", 200, 200, 20, WHITE);

        EndDrawing();
    }

    std::exit(EXIT_SUCCESS);
}