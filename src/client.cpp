#include <cmath>
#include <cstdlib>

#include "game.cpp"
#include "inc/networking.h"
#include "raylib.h"

static void InitializeNetworking(ENetHost*& client, ENetPeer*& peer) {
    if (!InitializeENet()) {
        TraceLog(LOG_FATAL, logMessages::enetInitializationFailed);
        // with LOG_FATAL, std::exit(EXIT_FAILURE) is automatically invoked
    }

    client = CreateClientHost();
    if (!client) {
        TraceLog(LOG_FATAL, logMessages::clientHostCreationFailed);
    }

    const ENetAddress* address = ResolveServerAddress();
    if (!address) {
        TraceLog(LOG_FATAL, logMessages::serverAddressResolutionFailed);
    }

    peer = InitiateServerConnection(*client, *address);
    if (!peer) {
        TraceLog(LOG_FATAL, logMessages::serverConnectionInitializationFailed);
    }

    bool connected = WaitForServerConnection(*client, *peer);
    for (std::uint8_t retry = 1; !connected && retry <= client::serverConnectionRetries; ++retry) {
        TraceLog(LOG_WARNING, "%s Retrying... (%d)",
                 logMessages::serverConnectionFailed, retry);
        connected = WaitForServerConnection(*client, *peer);
    }
    if (connected) {
        TraceLog(LOG_INFO, logMessages::serverConnectionSucceeded);
    } else {
        TraceLog(LOG_FATAL, logMessages::serverConnectionFailed);
    }
}

static void DrawCheckerboard(const Camera2D& camera, Vector2 viewportSize) {
    const Vector2 topLeft = GetScreenToWorld2D({0.0f, 0.0f}, camera);
    const Vector2 bottomRight = GetScreenToWorld2D(viewportSize, camera);

    constexpr int size = game::tileSize;
    const int firstCol = static_cast<int>(std::floor(topLeft.x / size));
    const int firstRow = static_cast<int>(std::floor(topLeft.y / size));
    const int endCol = static_cast<int>(std::ceil(bottomRight.x / size));
    const int endRow = static_cast<int>(std::ceil(bottomRight.y / size));

    for (int row = firstRow; row < endRow; ++row) {
        for (int col = firstCol; col < endCol; ++col) {
            const Color color = (row + col) % 2 == 0 ? WHITE : LIGHTGRAY;
            DrawRectangle(col * size, row * size, size, size, color);
        }
    }
}

int main() {
    ENetHost* client;
    ENetPeer* peer;
    // InitializeNetworking(client, peer);
    InitializeRaylib();

    Player player{.color = RED};

    Camera2D camera{};
    camera.target = player.position;

    constexpr float cameraFollowSpeed = 6.0f;
    constexpr Rectangle mapBounds{0.0f, 0.0f, game::mapWidth, game::mapHeight};

    while (!WindowShouldClose()) {  // run loop until user presses ESCAPE or Close button on the window
        const float dt = GetFrameTime();

        HandleMovement(player.position, player.velocity, dt);

        const Vector2 viewportSize{static_cast<float>(GetRenderWidth()), static_cast<float>(GetRenderHeight())};
        camera.offset = Vector2Scale(viewportSize, 0.5f);
        camera.zoom = viewportSize.x / GetScreenWidth() * 1.25f;
        const float blend = 1.0f - std::exp(-cameraFollowSpeed * dt);
        camera.target = Vector2Lerp(camera.target, player.position, blend);

        BeginDrawing();
        BeginMode2D(camera);

        DrawCheckerboard(camera, viewportSize);

        DrawRectangleLinesEx(mapBounds, 4.0f, BLACK);

        // TODO: DRAW THE PLAYER LIKE A PIXELATED BALL?
        // TODO: AFTER THAT, ADD A LITTLE GUN AND MAKE CAMERA LEAN TOWARD MOUSE DIRECTION
        DrawCircleV(player.position, game::playerRadius, player.color);

        EndMode2D();
        EndDrawing();
    }

    std::exit(EXIT_SUCCESS);
}