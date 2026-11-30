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

    Texture wabbit = LoadTexture("wabbit_alpha.png");

    while (!WindowShouldClose()) {  // run loop until user presses ESCAPE or Close button on the window
        BeginDrawing();

        ClearBackground(BLACK);

        DrawText("Hello Raylib", 200, 200, 20, WHITE);

        DrawTexture(wabbit, 400, 200, WHITE);

        EndDrawing();
    }

    UnloadTexture(wabbit);

    std::exit(EXIT_SUCCESS);
}