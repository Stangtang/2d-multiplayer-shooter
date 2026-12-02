#pragma once

#include <cstdlib>

#include "inc/resource_dir.h"
#include "raylib.h"

namespace window {
inline constexpr int width = 1280;
inline constexpr int height = 720;
inline constexpr const char* title = "game";
}  // namespace window

inline void InitializeRaylib() {
    SetConfigFlags(FLAG_VSYNC_HINT | FLAG_WINDOW_HIGHDPI);  // tell window to use vsync and work on high DPI displays

    // Create window and OpenGL context
    InitWindow(window::width, window::height, window::title);
    std::atexit(CloseWindow);

    SearchAndSetResourceDir("resources");  // find resources folder and set it as current working directory so we can load from it
}