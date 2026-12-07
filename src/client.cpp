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

    Player player{.position = {map::width / 2.0f, map::height / 2.0f},
                  .color = RED};

    const Vector2 viewportSize{static_cast<float>(GetRenderWidth()), static_cast<float>(GetRenderHeight())};
    Camera2D camera = CreateCamera(player.position, viewportSize);

    while (!WindowShouldClose()) {  // run loop until user presses ESCAPE or Close button on the window
        const float dt = GetFrameTime();

        UpdatePlayerMovement(player.position, player.velocity, dt);
        UpdatePlayerRotation(player, camera, viewportSize, dt);
        UpdateCameraFollow(camera, player.position, dt);

        BeginDrawing();
        BeginMode2D(camera);

        DrawBackground(camera, viewportSize);

        DrawBorderLines();

        // TODO: AFTER THAT, ADD A LITTLE GUN AND MAKE CAMERA LEAN TOWARD MOUSE DIRECTION
        DrawPlayer(player.position, player.color, player.facingRadians);

        EndMode2D();
        EndDrawing();
    }
}