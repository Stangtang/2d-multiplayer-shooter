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

static void DrawCheckerboard(const Camera2D& camera) {
    const Vector2 topLeft = GetScreenToWorld2D({0.0f, 0.0f}, camera);
    const Vector2 bottomRight = GetScreenToWorld2D({static_cast<float>(GetScreenWidth()), static_cast<float>(GetScreenHeight())}, camera);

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
    camera.zoom = 1.0f;

    while (!WindowShouldClose()) {  // run loop until user presses ESCAPE or Close button on the window
        const float dt = GetFrameTime();

        HandleMovement(player.position, player.velocity, dt);

        camera.offset = {GetScreenWidth() * 0.5f, GetScreenHeight() * 0.5f};

        constexpr float followSpeed = 8.0f;
        const float blend = 1.0f - std::exp(-followSpeed * dt);
        camera.target = Vector2Lerp(camera.target, player.position, blend);

        BeginDrawing();
        BeginMode2D(camera);

        DrawCheckerboard(camera);

        DrawRectangleLinesEx({0.0f, 0.0f, 1280.0f, 720.0f}, 4.0f, BLACK);

        // TODO: AFTER THAT, DRAW THE PLAYER LIKE A PIXELATED BALL?
        DrawCircleV(player.position, game::playerRadius, player.color);

        EndMode2D();
        EndDrawing();
    }

    std::exit(EXIT_SUCCESS);
}