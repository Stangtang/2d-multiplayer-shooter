#pragma once

#include <cstdlib>

#include "inc/resource_dir.h"
#include "raylib.h"

namespace window {
constexpr int width = 1280;
constexpr int height = 720;
constexpr const char* title = "pew pew";
}  // namespace window

namespace game {
// background
constexpr int tileSize = 80;

// player
constexpr float playerRadius = 20.0f;
constexpr float playerSpeed = 240.0f;

// controls
constexpr int keyMoveRight = KEY_D;
constexpr int keyMoveLeft = KEY_A;
constexpr int keyMoveDown = KEY_S;
constexpr int keyMoveUp = KEY_W;
}  // namespace game

void SetWindowIcon() {
    // TODO: IMPLEMENT THIS
}

void InitializeRaylib() {
    SetConfigFlags(FLAG_VSYNC_HINT | FLAG_WINDOW_HIGHDPI);  // tell window to use vsync and work on high DPI displays

    // Create window and OpenGL context
    InitWindow(window::width, window::height, window::title);
    std::atexit(CloseWindow);

    SearchAndSetResourceDir("resources");  // find resources folder and set it as current working directory so we can load from it

    SetWindowIcon();
}