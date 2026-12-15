#pragma once

#include <cmath>
#include <cstdlib>
#include <iterator>
#include <optional>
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
struct Swatch {
    const char* name;
    Color color;
};

// the position in this array is the color index sent over ENet
constexpr Swatch colors[] = {
    {"Cherry", {229, 51, 77, 255}},    {"Tangerine", {255, 119, 51, 255}},
    {"Lemon", {255, 218, 56, 255}},    {"Lime", {151, 218, 55, 255}},
    {"Clover", {39, 184, 91, 255}},    {"Mint", {19, 202, 170, 255}},
    {"Sky", {39, 185, 242, 255}},      {"Cobalt", {51, 102, 235, 255}},
    {"Indigo", {101, 81, 226, 255}},   {"Violet", {172, 82, 232, 255}},
    {"Bubblegum", {241, 89, 172, 255}}, {"Slate", {92, 113, 146, 255}},
};
static_assert(std::size(colors) == playerColorCount);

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

static void DrawRemotePlayer(const NetworkPlayer& remote, const PlayerPose& pose, const bool hit) {
    DrawPlayer({pose.x, pose.y}, pose.rotation, hit ? hitColor : player::colors[remote.colorIndex].color);

    // keep the ID upright and visible when players share starting position
    constexpr int fontSize = 20;
    constexpr Color labelColor{23, 52, 88, 240};
    const char* text = TextFormat("P%u", static_cast<unsigned>(remote.id));
    const int width = MeasureText(text, fontSize);
    const int x = static_cast<int>(std::round(pose.x)) - width / 2;
    const int y = static_cast<int>(std::round(pose.y - player::radius)) - fontSize - 14;
    DrawRectangle(x - 5, y - 2, width + 10, fontSize + 4, labelColor);
    DrawText(text, x, y, fontSize, WHITE);
}

static void SetPlayerIcon(const Color color) {
    constexpr float diameter = 2.0f * player::radius;
    constexpr int truncatedDiameter = static_cast<int>(diameter);
    constexpr int iconSize = truncatedDiameter + (truncatedDiameter < diameter ? 1 : 0);
    constexpr float center = player::radius;

    const RenderTexture2D target = LoadRenderTexture(iconSize, iconSize);
    if (target.id == 0) return;

    BeginTextureMode(target);
    ClearBackground(BLANK);
    DrawPlayerCircle({center, center}, color);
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

    SearchAndSetResourceDir("resources");  // find resources folder and set it as current working directory so we can load from it

    SetPlayerIcon(player::colors[0].color);
}

std::mt19937& getRNG() {
    // use thread_local to avoid race conditions if called concurrently
    // I don't see a need for multiple threads for now so this is just in case
    static thread_local std::random_device rd;
    static thread_local std::mt19937 gen(rd());
    return gen;
}

namespace colorPicker {
constexpr Color ink{32, 41, 65, 255};
constexpr Color paper{250, 252, 255, 255};
constexpr int columns = 4;
constexpr int rows = (playerColorCount + columns - 1) / columns;
constexpr int side = 80;
constexpr int gap = 16;
constexpr int gridWidth = columns * (side + gap) - gap;
constexpr int gridHeight = rows * (side + gap) - gap;
constexpr int randomButton = playerColorCount;  // follows the last swatch

static void DrawPanel(int height) {
    const int width = gridWidth + 80;
    const int x = (GetScreenWidth() - width) / 2;
    const int y = (GetScreenHeight() - height) / 2;
    const Camera2D screen{{}, {}, 0.0f, 1.0f};
    DrawBackground(screen, {float(GetScreenWidth()), float(GetScreenHeight())});
    DrawRectangle(0, 0, GetScreenWidth(), GetScreenHeight(), {163, 189, 225, 144});
    DrawRectangle(x + 8, y + 8, width, height, {32, 41, 65, 64});
    DrawRectangle(x, y, width, height, ink);
    DrawRectangle(x + 4, y + 4, width - 8, height - 8, paper);
}

static void DrawCenteredText(const char* text, int y, int size) {
    DrawText(text, (GetScreenWidth() - MeasureText(text, size)) / 2, y, size, ink);
}

static void DrawButton(Rectangle box, Color color, bool hovered, bool pressed) {
    if (pressed) color = ColorLerp(color, BLACK, 0.18f);
    DrawRectangleRec(box, color);
    const float bevel = pressed ? 2.0f : 8.0f;
    DrawRectangleRec({box.x, box.y + box.height - bevel, box.width, bevel}, ColorLerp(color, BLACK, 0.22f));
    DrawRectangleLinesEx(box, 3, ink);
    if (hovered) {
        DrawRectangleLinesEx({box.x + 5, box.y + 5, box.width - 10, box.height - 10}, 3, WHITE);
    }
}

static void DrawRandomLabel(Rectangle button) {
    const int x = (GetScreenWidth() - MeasureText("Random", 30) - 40) / 2;
    const int y = static_cast<int>(button.y) + 16;
    DrawRectangle(x, y, 28, 28, WHITE);
    for (int i = 0; i < 9; i += 2) {  // five dots on a die
        DrawRectangle(x + 4 + (i % 3) * 8, y + 4 + (i / 3) * 8, 4, 4, ink);
    }
    DrawText("Random", x + 40, y - 1, 30, WHITE);
}

static std::optional<ColorIndex> ChoosePlayerColor() {
    constexpr int panelHeight = 160 + gridHeight + 28 + 64 + 36;
    int pressed = -1;
    while (!WindowShouldClose()) {
        // still works on high DPI
        const int left = (GetScreenWidth() - gridWidth) / 2;
        const int top = (GetScreenHeight() - panelHeight) / 2;
        const int gridTop = top + 160;
        const Vector2 mouse = GetMousePosition();
        int hovered = -1;

        BeginDrawing();
        DrawPanel(panelHeight);
        DrawCenteredText("Choose your color", top + 32, 40);
        for (int i = 0; i < playerColorCount; ++i) {
            const int x = left + (i % columns) * (side + gap);
            const int y = gridTop + (i / columns) * (side + gap);
            const Rectangle square{float(x), float(y), side, side};
            if (CheckCollisionPointRec(mouse, square)) hovered = i;
            DrawButton(square, player::colors[i].color, hovered == i, pressed == i && hovered == i);
        }

        const Rectangle random{float(left), float(gridTop + gridHeight + 28), gridWidth, 64};
        if (CheckCollisionPointRec(mouse, random)) hovered = randomButton;
        DrawButton(random, ink, hovered == randomButton, pressed == randomButton && hovered == randomButton);
        DrawRandomLabel(random);

        if (hovered >= 0 && hovered < playerColorCount) {
            const auto& swatch = player::colors[hovered];
            const char* label = TextFormat("Join as %s", swatch.name);
            const int x = (GetScreenWidth() - MeasureText(label, 20) - 64) / 2;
            DrawPlayerCircle({float(x + 25), float(top + 112)}, swatch.color);
            DrawText(label, x + 64, top + 102, 20, ink);
        } else {
            DrawCenteredText(hovered == randomButton ? "Join with a random color" : "Click a square to join",
                             top + 102, 20);
        }

        // finish the click here so holding won't trigger gameplay
        if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) pressed = hovered;
        const bool released = IsMouseButtonReleased(MOUSE_BUTTON_LEFT);
        EndDrawing();

        if (!released) continue;
        if (pressed >= 0 && pressed == hovered) {
            if (pressed == randomButton) {
                std::uniform_int_distribution<int> pick(0, playerColorCount - 1);
                return static_cast<ColorIndex>(pick(getRNG()));
            }
            return static_cast<ColorIndex>(pressed);
        }
        pressed = -1;
    }
    return std::nullopt;
}

static void DrawConnecting(Color color) {
    const int centerY = GetScreenHeight() / 2;
    BeginDrawing();
    DrawPanel(200);
    DrawPlayerCircle({GetScreenWidth() * 0.5f, float(centerY - 36)}, color);
    DrawCenteredText("Connecting...", centerY + 16, 30);
    EndDrawing();
}
}  // namespace colorPicker

static Camera2D CreateCamera(const Vector2 target, const Vector2 viewportSize) {
    const float dpiScale = viewportSize.x / GetScreenWidth();

    return {.offset = Vector2Scale(viewportSize, 0.5f),
            .target = target,
            .rotation = 0,
            .zoom = camera::zoom * dpiScale};
}

static Player CreatePlayer(const PlayerId id, const Color color) {
    Vector2 position = {map::width / 2.0f, map::height / 2.0f};  // TODO: find random spawn position not occupied by another player

    std::uniform_real_distribution<float> dist(0.0f, 2.0f * PI);
    const float rotation = dist(getRNG());

    return {.id = id, .position = position, .rotation = rotation, .color = color};
}