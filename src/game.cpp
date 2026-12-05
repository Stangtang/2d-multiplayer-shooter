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
constexpr int width = 1200;
constexpr int height = 640;

constexpr int tileSize = 40;
constexpr Color tileColor1 = WHITE;
constexpr Color tileColor2 = LIGHTGRAY;

constexpr float borderLineThickness = 5.0f;
constexpr Color borderLineColor = BLACK;
}  // namespace map

namespace camera {
constexpr float followSpeed = 6.0f;
constexpr float zoom = 1.00f;
}  // namespace camera

namespace player {
constexpr float radius = 25.0f;
constexpr float acceleration = 2000.0f;
constexpr float deceleration = acceleration;  // probably best to keep acceleration and deceleration equal so reversing direction feels consistent
constexpr float topSpeed = 450.0f;

constexpr int cellsPerSide = 14;
constexpr int flatEdgeCells = 4;
}  // namespace player

namespace controls {
constexpr int moveRight = KEY_D;
constexpr int moveLeft = KEY_A;
constexpr int moveDown = KEY_S;
constexpr int moveUp = KEY_W;
}  // namespace controls

struct Player {
    Vector2 position = {map::width / 2.0f, map::height / 2.0f};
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

static void HandlePlayerMovement(Vector2& position, Vector2& velocity, const float dt) {
    Vector2 direction = {0.0f, 0.0f};
    if (IsKeyDown(controls::moveRight)) direction.x += 1.0f;
    if (IsKeyDown(controls::moveLeft)) direction.x -= 1.0f;
    if (IsKeyDown(controls::moveDown)) direction.y += 1.0f;
    if (IsKeyDown(controls::moveUp)) direction.y -= 1.0f;

    const bool hasInput = direction.x != 0.0f || direction.y != 0.0f;
    const float acceleration = hasInput ? player::acceleration : player::deceleration;

    const Vector2 targetVelocity = Vector2Scale(Vector2Normalize(direction), player::topSpeed);
    velocity = Vector2MoveTowards(velocity, targetVelocity, acceleration * dt);

    const Vector2 displacement = Vector2Scale(velocity, dt);
    const Vector2 nextPosition = Vector2Add(position, displacement);

    position.x = Clamp(nextPosition.x,
                       player::radius,
                       map::width - player::radius);
    position.y = Clamp(nextPosition.y,
                       player::radius,
                       map::height - player::radius);

    // if position has been clamped, stop moving along that direction
    if (position.x != nextPosition.x) velocity.x = 0.0f;
    if (position.y != nextPosition.y) velocity.y = 0.0f;
}

static Camera2D CreateCamera(Vector2 target, Vector2 viewportSize) {
    const float dpiScale = viewportSize.x / GetScreenWidth();

    Camera2D camera{.offset = Vector2Scale(viewportSize, 0.5f),
                    .target = target,
                    .rotation = 0,
                    .zoom = camera::zoom * dpiScale};
    return camera;
}

static void UpdateCameraFollow(Camera2D& camera, Vector2 targetPosition, const float dt) {
    const float blend = 1.0f - std::exp(-camera::followSpeed * dt);
    camera.target = Vector2Lerp(camera.target, targetPosition, blend);
}

static void DrawBackground(const Camera2D& camera, Vector2 viewportSize) {
    const Vector2 topLeft = GetScreenToWorld2D({0.0f, 0.0f}, camera);
    const Vector2 bottomRight = GetScreenToWorld2D(viewportSize, camera);

    const int firstCol = std::floor(topLeft.x / map::tileSize);
    const int firstRow = std::floor(topLeft.y / map::tileSize);
    const int endCol = std::ceil(bottomRight.x / map::tileSize);
    const int endRow = std::ceil(bottomRight.y / map::tileSize);

    for (int row = firstRow; row < endRow; ++row) {
        for (int col = firstCol; col < endCol; ++col) {
            const Color color = (row + col) % 2 == 0 ? map::tileColor1 : map::tileColor2;
            DrawRectangle(col * map::tileSize, row * map::tileSize, map::tileSize, map::tileSize, color);
        }
    }
}

static void DrawBorderLines() {
    constexpr Rectangle dimensions{-map::borderLineThickness,
                                   -map::borderLineThickness,
                                   map::width + 2 * map::borderLineThickness,
                                   map::height + 2 * map::borderLineThickness};
    DrawRectangleLinesEx(dimensions, map::borderLineThickness, map::borderLineColor);
}

static void DrawPlayer(Vector2 center, Color fill) {
    constexpr float gridCenterIndex = (player::cellsPerSide - 1) * 0.5f;

    // on the top row, put the circle cutoff between the last included cell and the first excluded cell
    // the other edges follow by symmetry
    constexpr float lastIncludedEdgeX = (player::flatEdgeCells - 1) * 0.5f;
    constexpr float firstExcludedEdgeX = lastIncludedEdgeX + 1.0f;
    constexpr float outerRadiusSquared = gridCenterIndex * gridCenterIndex +
                                         (lastIncludedEdgeX * lastIncludedEdgeX + firstExcludedEdgeX * firstExcludedEdgeX) * 0.5f;

    const float innerRadius = std::sqrt(outerRadiusSquared) - 1.0f;
    const float innerRadiusSquared = innerRadius * innerRadius;

    const float highlightRadius = innerRadius * 0.45f;
    const float highlightRadiusSquared = highlightRadius * highlightRadius;

    // const Color outline = ColorBrightness(fill, -0.40f);  // darken by 40%
    const Color outline = ColorLerp(fill, BLACK, 0.4f);  // 40% closer to black
    const Color highlight = ColorLerp(fill, WHITE, 0.4f);

    const float cellSize = 2.0f * player::radius / player::cellsPerSide;
    const Vector2 gridTopLeft{center.x - player::radius, center.y - player::radius};

    for (int row = 0; row < player::cellsPerSide; ++row) {
        const float offsetY = row - gridCenterIndex;

        for (int column = 0; column < player::cellsPerSide; ++column) {
            const float offsetX = column - gridCenterIndex;
            const float distanceSquared = offsetX * offsetX + offsetY * offsetY;

            if (distanceSquared > outerRadiusSquared) {
                continue;
            }

            Color cellColor = fill;
            if (distanceSquared > innerRadiusSquared) {
                cellColor = outline;
            } else if (distanceSquared <= highlightRadiusSquared) {
                cellColor = highlight;
            }

            const Rectangle cellBounds{
                gridTopLeft.x + column * cellSize,
                gridTopLeft.y + row * cellSize,
                cellSize,
                cellSize};
            DrawRectangleRec(cellBounds, cellColor);
        }
    }
}