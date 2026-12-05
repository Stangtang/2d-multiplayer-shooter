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

namespace map {
constexpr int mapWidth = 1280;
constexpr int mapHeight = 720;

constexpr int tileSize = 40;
constexpr Color tileColor1 = WHITE;
constexpr Color tileColor2 = LIGHTGRAY;

constexpr float borderLineThickness = 5.0f;
constexpr Color borderLineColor = BLACK;
}  // namespace map

namespace game {  // TODO: use multiple smaller namespaces
// camera
constexpr float cameraFollowSpeed = 6.0f;
constexpr float cameraZoom = 1.20f;

// player
constexpr float playerRadius = 25.0f;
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
    Vector2 position = {map::mapWidth / 2.0f, map::mapHeight / 2.0f};
    Vector2 velocity = {0.0f, 0.0f};
    Color color;
};

static void SetWindowIcon() {
    // TODO: IMPLEMENT THIS
}

static void InitializeRaylib() {
    SetConfigFlags(FLAG_VSYNC_HINT | FLAG_WINDOW_HIGHDPI);

    // Create window and OpenGL context
    InitWindow(window::width, window::height, window::title);
    std::atexit(CloseWindow);

    SearchAndSetResourceDir("resources");  // find resources folder and set it as current working directory so we can load from it

    SetWindowIcon();
}

static void HandleMovement(Vector2& playerPosition, Vector2& playerVelocity, const float dt) {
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
                             map::mapWidth - game::playerRadius);
    playerPosition.y = Clamp(nextPosition.y,
                             game::playerRadius,
                             map::mapHeight - game::playerRadius);

    // if position has been clamped, stop moving along that direction
    if (playerPosition.x != nextPosition.x) playerVelocity.x = 0.0f;
    if (playerPosition.y != nextPosition.y) playerVelocity.y = 0.0f;
}

static void UpdateCameraFollow(Camera2D& camera, Vector2 targetPosition, const float dt) {
    const float blend = 1.0f - std::exp(-game::cameraFollowSpeed * dt);
    camera.target = Vector2Lerp(camera.target, targetPosition, blend);
}

static void DrawBackground(const Camera2D& camera, Vector2 viewportSize) {
    const Vector2 topLeft = GetScreenToWorld2D({0.0f, 0.0f}, camera);
    const Vector2 bottomRight = GetScreenToWorld2D(viewportSize, camera);

    const int firstCol = static_cast<int>(std::floor(topLeft.x / map::tileSize));
    const int firstRow = static_cast<int>(std::floor(topLeft.y / map::tileSize));
    const int endCol = static_cast<int>(std::ceil(bottomRight.x / map::tileSize));
    const int endRow = static_cast<int>(std::ceil(bottomRight.y / map::tileSize));

    for (int row = firstRow; row < endRow; ++row) {
        for (int col = firstCol; col < endCol; ++col) {
            const Color color = (row + col) % 2 == 0 ? map::tileColor1 : map::tileColor2;
            DrawRectangle(col * map::tileSize, row * map::tileSize, map::tileSize, map::tileSize, color);
        }
    }
}

static void DrawBorderLines() {
    static constexpr Rectangle dimensions{-map::borderLineThickness,
                                          -map::borderLineThickness,
                                          map::mapWidth + 2 * map::borderLineThickness,
                                          map::mapHeight + 2 * map::borderLineThickness};
    DrawRectangleLinesEx(dimensions, map::borderLineThickness, map::borderLineColor);
}