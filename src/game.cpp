#pragma once

#include <cmath>
#include <cstdlib>
#include <random>

#include "inc/networking.h"
#include "inc/resource_dir.h"
#include "inc/world.h"
#include "raylib.h"
#include "raymath.h"
#include "rlgl.h"

namespace window {
constexpr int width = 1280;
constexpr int height = 720;
constexpr const char* title = "Multiplayer Shooter";
constexpr Color iconColor = RED;  // TODO: pick random icon color on launch
}  // namespace window

namespace map {
constexpr int tileSize = 40;
constexpr Color tileColor1 = WHITE;
constexpr Color tileColor2 = LIGHTGRAY;

constexpr float borderLineThickness = 5.0f;
constexpr Color borderLineColor = BLACK;
}  // namespace map

namespace camera {
constexpr float followSpeed = 6.0f;
constexpr float lookAheadFraction = 0.15f;
constexpr float maxLookAhead = 15.0f;
static_assert(lookAheadFraction < 1.0f);
constexpr float zoom = 1.00f;
}  // namespace camera

namespace player {
constexpr float gunWidth = 8.0f;

constexpr float acceleration = 2000.0f;
constexpr float deceleration = acceleration;  // probably best to keep acceleration and deceleration equal so reversing direction feels consistent
constexpr float topSpeed = 450.0f;

constexpr float turnResponsiveness = 11.0f;

constexpr int gridLengthCells = 14;
constexpr int flatEdgeWidthCells = 4;
}  // namespace player

constexpr Color hitColor{255, 179, 30, 255};

namespace controls {
constexpr int moveRight = KEY_D;
constexpr int moveLeft = KEY_A;
constexpr int moveDown = KEY_S;
constexpr int moveUp = KEY_W;
constexpr int shoot = MOUSE_BUTTON_LEFT;
constexpr int logSnapshot = KEY_F3;
}  // namespace controls

struct Player {
    PlayerId id;
    Vector2 position;
    Vector2 velocity = {0.0f, 0.0f};
    float rotation;
    Color color;
    float shotCooldown = 0.0f;
};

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

static float ExponentialBlend(const float rate, const float dt) {
    return 1.0f - std::exp(-rate * dt);
}

static Vector2 GetMouseViewportPosition(const Vector2 viewportSize) {
    Vector2 mouse = GetMousePosition();
    mouse.x *= viewportSize.x / GetScreenWidth();
    mouse.y *= viewportSize.y / GetScreenHeight();
    return mouse;
}

static void UpdateCameraFollow(Camera2D& camera, const Vector2 playerPosition, const Vector2 mouse, const float dt) {
    const Vector2 aim = Vector2Subtract(GetScreenToWorld2D(mouse, camera), playerPosition);
    const float aimDistance = Vector2Length(aim);
    Vector2 target = playerPosition;

    if (aimDistance > player::radius) {
        const float lookAhead = std::fmin((aimDistance - player::radius) * camera::lookAheadFraction, camera::maxLookAhead);
        target = Vector2Add(target, Vector2Scale(aim, lookAhead / aimDistance));
    }

    const float blend = ExponentialBlend(camera::followSpeed, dt);
    camera.target = Vector2Lerp(camera.target, target, blend);
}

static void UpdatePlayerRotation(float& rotation, const Vector2 position, const Camera2D& camera, const Vector2 mouse, const float dt) {
    const Vector2 mouseWorld = GetScreenToWorld2D(mouse, camera);
    const Vector2 aim = Vector2Subtract(mouseWorld, position);
    if (Vector2LengthSqr(aim) <= 1.0f) return;

    constexpr float fullTurn = 2.0f * PI;
    const float target = std::atan2(aim.y, aim.x);
    const float delta = std::remainder(target - rotation, fullTurn);
    const float blend = ExponentialBlend(player::turnResponsiveness, dt);

    rotation = std::remainder(rotation + delta * blend, fullTurn);
}

static bool RequestShot(Player& player, const float dt) {
    player.shotCooldown = std::fmax(0.0f, player.shotCooldown - dt);
    if (player.shotCooldown > 0.0f || !IsMouseButtonDown(controls::shoot)) return false;
    player.shotCooldown = bullet::cooldownMs / 1000.0f;
    return true;
}

static void DrawBullet(const NetworkBullet& shot) {
    const Vector2 center{shot.x, shot.y};
    const Vector2 offset{shot.dx * bullet::capOffset, shot.dy * bullet::capOffset};
    const Vector2 rear = Vector2Subtract(center, offset);
    const Vector2 front = Vector2Add(center, offset);
    DrawLineEx(rear, front, 2.0f * bullet::radius, BLACK);
    DrawCircleV(rear, bullet::radius, BLACK);
    DrawCircleV(front, bullet::radius, BLACK);
}

static void DrawBackground(const Camera2D& camera, const Vector2 viewportSize) {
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

static void DrawPlayerCircle(const Vector2 center, const Color fillColor) {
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
}

static void DrawPlayer(const Vector2 position, const float rotation, const Color color) {
    rlPushMatrix();
    rlTranslatef(position.x, position.y, 0.0f);
    rlRotatef(rotation * RAD2DEG, 0.0f, 0.0f, 1.0f);

    DrawPlayerCircle({0.0f, 0.0f}, color);
    DrawRectangleRec({player::gunOffset, -player::gunWidth * 0.5f, player::gunLength, player::gunWidth}, BLACK);

    rlPopMatrix();
}

static void DrawRemotePlayer(const PlayerId id, const PlayerPose& pose, const bool hit) {
    DrawPlayer({pose.x, pose.y}, pose.rotation, hit ? hitColor : BLUE);

    // keep the ID upright and visible when players share starting position
    constexpr int fontSize = 20;
    constexpr Color labelColor{23, 52, 88, 240};
    const char* text = TextFormat("P%u", static_cast<unsigned>(id));
    const int width = MeasureText(text, fontSize);
    const int x = static_cast<int>(std::round(pose.x)) - width / 2;
    const int y = static_cast<int>(std::round(pose.y - player::radius)) - fontSize - 14;
    DrawRectangle(x - 5, y - 2, width + 10, fontSize + 4, labelColor);
    DrawText(text, x, y, fontSize, WHITE);
}

static void SetWindowIcon() {
    // const int iconSize = static_cast<int>(std::ceil(2.0f * player::radius));
    constexpr float diameter = 2.0f * player::radius;
    constexpr int truncatedDiameter = static_cast<int>(diameter);
    constexpr int iconSize = truncatedDiameter + (truncatedDiameter < diameter ? 1 : 0);
    constexpr float center = player::radius;

    const RenderTexture2D target = LoadRenderTexture(iconSize, iconSize);
    if (target.id == 0) return;

    BeginTextureMode(target);
    ClearBackground(BLANK);
    DrawPlayerCircle({center, center}, window::iconColor);
    EndTextureMode();

    Image icon = LoadImageFromTexture(target.texture);
    UnloadRenderTexture(target);
    if (icon.data == nullptr) return;

    ImageFlipVertical(&icon);
    ImageFormat(&icon, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8);
    SetWindowIcon(icon);
    UnloadImage(icon);
}

static void InitializeRaylib() {
    SetConfigFlags(FLAG_VSYNC_HINT | FLAG_WINDOW_HIGHDPI);

    InitWindow(window::width, window::height, window::title);  // create window and OpenGL context
    std::atexit(CloseWindow);

    SearchAndSetResourceDir("resources");  // find resources folder and set i,t as current working directory so we can load from it

    SetWindowIcon();
}

std::mt19937& getRNG() {
    // use thread_local to avoid race conditions if called concurrently
    // I don't see a need for multiple threads for now so this is just in case
    static thread_local std::random_device rd;
    static thread_local std::mt19937 gen(rd());
    return gen;
}

static Camera2D CreateCamera(const Vector2 target, const Vector2 viewportSize) {
    const float dpiScale = viewportSize.x / GetScreenWidth();

    return {.offset = Vector2Scale(viewportSize, 0.5f),
            .target = target,
            .rotation = 0,
            .zoom = camera::zoom * dpiScale};
}

static Player CreatePlayer(const PlayerId id) {
    Vector2 position = {map::width / 2.0f, map::height / 2.0f};  // TODO: find random spawn position not occupied by another player

    std::uniform_real_distribution<float> dist(0.0f, 2.0f * PI);
    const float rotation = dist(getRNG());

    Color color = RED;  // TODO: let user select color or pick random color

    return {.id = id, .position = position, .rotation = rotation, .color = color};
}