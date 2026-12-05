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

int main() {
    ENetHost* client;
    ENetPeer* peer;
    // InitializeNetworking(client, peer);
    InitializeRaylib();

    Player player{.color = RED};

    Camera2D camera{};
    camera.target = player.position;
    const Vector2 viewportSize{static_cast<float>(GetRenderWidth()), static_cast<float>(GetRenderHeight())};
    camera.offset = Vector2Scale(viewportSize, 0.5f);
    const float dpiZoom = viewportSize.x / GetScreenWidth();
    camera.zoom = dpiZoom * game::cameraZoom;

    while (!WindowShouldClose()) {  // run loop until user presses ESCAPE or Close button on the window
        const float dt = GetFrameTime();

        HandleMovement(player.position, player.velocity, dt);

        UpdateCameraFollow(camera, player.position, dt);

        BeginDrawing();
        BeginMode2D(camera);

        DrawBackground(camera, viewportSize);

        DrawRectangleLinesEx(game::mapBounds, 4.0f, BLACK);

        // TODO: DRAW THE PLAYER LIKE A PIXELATED BALL?
        // TODO: AFTER THAT, ADD A LITTLE GUN AND MAKE CAMERA LEAN TOWARD MOUSE DIRECTION
        DrawCircleV(player.position, game::playerRadius, player.color);

        EndMode2D();
        EndDrawing();
    }

    std::exit(EXIT_SUCCESS);
}