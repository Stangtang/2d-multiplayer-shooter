#pragma once

#include <cstdlib>

#include "inc/resource_dir.h"
#include "raylib.h"
#include "raymath.h"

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
constexpr float playerAcceleration = 1000.0f;
constexpr float playerDeceleration = 1500.0f;
constexpr float playerTopSpeed = 500.0f;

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

void HandleMovement(Vector2& playerPosition, Vector2& playerVelocity, const float& dt) {
    Vector2 direction = {0.0f, 0.0f};
    if (IsKeyDown(game::keyMoveRight)) direction.x += 1.0f;
    if (IsKeyDown(game::keyMoveLeft)) direction.x -= 1.0f;
    if (IsKeyDown(game::keyMoveDown)) direction.y += 1.0f;
    if (IsKeyDown(game::keyMoveUp)) direction.y -= 1.0f;

    const bool hasInput = direction.x != 0.0f || direction.y != 0.0f;
    const float accel = hasInput ? game::playerAcceleration : game::playerDeceleration;

    const Vector2 directionNormalized = Vector2Normalize(direction);
    const Vector2 targetVelocity = Vector2Scale(directionNormalized, game::playerTopSpeed);
    playerVelocity = Vector2MoveTowards(playerVelocity, targetVelocity, accel * dt);

    const Vector2 dv = Vector2Scale(playerVelocity, dt);
    const Vector2 nextPos = Vector2Add(playerPosition, dv);
    playerPosition.x = Clamp(nextPos.x,
                             game::playerRadius,
                             window::width - game::playerRadius);
    playerPosition.y = Clamp(nextPos.y,
                             game::playerRadius,
                             window::height - game::playerRadius);

    // if position has been clamped, stop moving
    if (playerPosition.x != nextPos.x) playerVelocity.x = 0.0f;
    if (playerPosition.y != nextPos.y) playerVelocity.y = 0.0f;
}