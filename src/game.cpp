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
constexpr int mapWidth = 1280;
constexpr int mapHeight = 720;

// background
constexpr int tileSize = 40;

// player
constexpr float playerRadius = 20.0f;
constexpr float playerAcceleration = 2000.0f;
constexpr float playerDeceleration = playerAcceleration;  // probably best to keep acceleration and deceleration equal so reversing direction feels consistent
constexpr float playerTopSpeed = 450.0f;

// controls
constexpr int keyMoveRight = KEY_D;
constexpr int keyMoveLeft = KEY_A;
constexpr int keyMoveDown = KEY_S;
constexpr int keyMoveUp = KEY_W;
}  // namespace game

struct Player {
    Vector2 position = {game::mapWidth / 2.0f, game::mapHeight / 2.0f};
    Vector2 velocity = {0.0f, 0.0f};
    Color color;
};

void SetWindowIcon() {
    // TODO: IMPLEMENT THIS
}

void InitializeRaylib() {
    SetConfigFlags(FLAG_VSYNC_HINT | FLAG_WINDOW_HIGHDPI);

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
    const float acceleration = hasInput ? game::playerAcceleration : game::playerDeceleration;

    const Vector2 targetVelocity = Vector2Scale(Vector2Normalize(direction), game::playerTopSpeed);
    playerVelocity = Vector2MoveTowards(playerVelocity, targetVelocity, acceleration * dt);

    const Vector2 displacement = Vector2Scale(playerVelocity, dt);
    const Vector2 nextPosition = Vector2Add(playerPosition, displacement);

    playerPosition.x = Clamp(nextPosition.x,
                             game::playerRadius,
                             game::mapWidth - game::playerRadius);
    playerPosition.y = Clamp(nextPosition.y,
                             game::playerRadius,
                             game::mapHeight - game::playerRadius);

    // if position has been clamped, stop moving along that direction
    if (playerPosition.x != nextPosition.x) playerVelocity.x = 0.0f;
    if (playerPosition.y != nextPosition.y) playerVelocity.y = 0.0f;
}