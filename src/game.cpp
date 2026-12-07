#pragma once

#include <cmath>
#include <cstdlib>

#include "inc/resource_dir.h"
#include "raylib.h"
#include "raymath.h"
#include "rlgl.h"

namespace window {
constexpr int width = 1280;
constexpr int height = 720;
constexpr const char* title = "pew pew";
constexpr Color iconColor = RED;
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

constexpr int gridLengthCells = 14;
constexpr int flatEdgeWidthCells = 4;
}  // namespace player

namespace controls {
constexpr int moveRight = KEY_D;
constexpr int moveLeft = KEY_A;
constexpr int moveDown = KEY_S;
constexpr int moveUp = KEY_W;
}  // namespace controls

struct Player {
    Vector2 position;
    Vector2 velocity = {0.0f, 0.0f};
    float facingRadians = 0.0f;
    Color color;
};

static void SetWindowIcon();

static void InitializeRaylib() {
    SetConfigFlags(FLAG_VSYNC_HINT | FLAG_WINDOW_HIGHDPI);

    // Create window and OpenGL context
    InitWindow(window::width, window::height, window::title);
    std::atexit(CloseWindow);

    SearchAndSetResourceDir("resources");  // find resources folder and set it as current working directory so we can load from it

    SetWindowIcon();
}

static Camera2D CreateCamera(Vector2 target, Vector2 viewportSize) {
    const float dpiScale = viewportSize.x / GetScreenWidth();

    Camera2D camera{.offset = Vector2Scale(viewportSize, 0.5f),
                    .target = target,
                    .rotation = 0,
                    .zoom = camera::zoom * dpiScale};
    return camera;
}

static void UpdatePlayerMovement(Vector2& position, Vector2& velocity, const float dt) {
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

static void UpdatePlayerRotation(Player& player, const Camera2D& camera, Vector2 viewportSize, float dt) {
    constexpr float aimResponse = 12.0f;

    const Vector2 mouse = GetMousePosition();
    const Vector2 mousePixels{
        mouse.x * (viewportSize.x / GetScreenWidth()),
        mouse.y * (viewportSize.y / GetScreenHeight())};
    const Matrix screenToWorld = MatrixInvert(GetCameraMatrix2D(camera));
    const Vector2 mouseWorld = Vector2Transform(mousePixels, screenToWorld);
    const Vector2 toMouse = Vector2Subtract(mouseWorld, player.position);

    if (Vector2LengthSqr(toMouse) < 1.0f) return;

    const float target = std::atan2(toMouse.y, toMouse.x);
    const float turn = std::remainder(target - player.facingRadians, 2.0f * PI);
    const float blend = 1.0f - std::exp(-aimResponse * dt);
    player.facingRadians += turn * blend;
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

static void DrawPlayer(Vector2 center, Color fillColor, float facingRadians) {
    rlPushMatrix();
    rlTranslatef(center.x, center.y, 0.0f);
    rlRotatef(facingRadians * RAD2DEG, 0.0f, 0.0f, 1.0f);

    constexpr float gridCenterIndex = (player::gridLengthCells - 1) * 0.5f;

    constexpr float lastIncludedXOffsetCells = (player::flatEdgeWidthCells - 1) * 0.5f;
    constexpr float firstExcludedXOffsetCells = lastIncludedXOffsetCells + 1.0f;
    constexpr float edgeCutoffXCellsSquared = (lastIncludedXOffsetCells * lastIncludedXOffsetCells + firstExcludedXOffsetCells * firstExcludedXOffsetCells) * 0.5f;
    constexpr float outerRadiusCellsSquared = gridCenterIndex * gridCenterIndex + edgeCutoffXCellsSquared;

    constexpr float outlineThicknessCells = 1.0f;
    const float innerRadiusCells = std::sqrt(outerRadiusCellsSquared) - outlineThicknessCells;
    const float innerRadiusCellsSquared = innerRadiusCells * innerRadiusCells;
    const float highlightRadiusCells = innerRadiusCells * 0.45f;
    const float highlightRadiusCellsSquared = highlightRadiusCells * highlightRadiusCells;

    const Color outlineColor = ColorLerp(fillColor, BLACK, 0.4f);
    const Color highlightColor = ColorLerp(fillColor, WHITE, 0.4f);

    constexpr float diameter = 2.0f * player::radius;
    constexpr float cellSize = diameter / player::gridLengthCells;
    const Vector2 gridTopLeft{center.x - player::radius, center.y - player::radius};

    for (int row = 0; row < player::gridLengthCells; ++row) {
        const float rowOffsetCells = row - gridCenterIndex;
        for (int column = 0; column < player::gridLengthCells; ++column) {
            const float columnOffsetCells = column - gridCenterIndex;
            const float distanceCellsSquared = columnOffsetCells * columnOffsetCells + rowOffsetCells * rowOffsetCells;

            if (distanceCellsSquared > outerRadiusCellsSquared) {
                continue;
            }

            Color cellColor = fillColor;
            if (distanceCellsSquared > innerRadiusCellsSquared) {
                cellColor = outlineColor;
            } else if (distanceCellsSquared <= highlightRadiusCellsSquared) {
                cellColor = highlightColor;
            }

            const Rectangle cellBounds{
                gridTopLeft.x + column * cellSize,
                gridTopLeft.y + row * cellSize,
                cellSize,
                cellSize};
            DrawRectangleRec(cellBounds, cellColor);
        }
    }

    rlPopMatrix();
}

static void SetWindowIcon() {
    const int iconSize = static_cast<int>(std::ceil(2.0f * player::radius));
    constexpr float center = player::radius;

    const RenderTexture2D target = LoadRenderTexture(iconSize, iconSize);
    if (target.id == 0) return;

    BeginTextureMode(target);
    ClearBackground(BLANK);
    DrawPlayer({center, center}, window::iconColor, 0);
    EndTextureMode();

    Image icon = LoadImageFromTexture(target.texture);
    UnloadRenderTexture(target);
    if (icon.data == nullptr) return;

    ImageFlipVertical(&icon);
    ImageFormat(&icon, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8);
    SetWindowIcon(icon);
    UnloadImage(icon);
}