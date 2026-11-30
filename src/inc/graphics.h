#pragma once

#include <cstdlib>

#include "raylib.h"
#include "resource_dir.h"

namespace window {
inline constexpr int width = 800;
inline constexpr int height = 600;
inline constexpr const char* title = "shooter";
}  // namespace window

inline void InitializeRaylib() {
    SetConfigFlags(FLAG_VSYNC_HINT | FLAG_WINDOW_HIGHDPI);  // tell window to use vsync and work on high DPI displays

    // Create the window and OpenGL context
    InitWindow(window::width, window::height, window::title);
    std::atexit(CloseWindow);

    SearchAndSetResourceDir("resources");  // find the resources folder and set it as the current working directory so we can load from it
}