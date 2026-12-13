#include <vector>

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

    Player player = CreatePlayer();
    std::vector<Bullet> bullets;

    const Vector2 viewportSize{static_cast<float>(GetRenderWidth()), static_cast<float>(GetRenderHeight())};
    Camera2D camera = CreateCamera(player.position, viewportSize);

    while (!WindowShouldClose()) {  // run loop until user presses Escape or clicks the close button on the window
        const float dt = GetFrameTime();
        const Vector2 mouse = GetMouseViewportPosition(viewportSize);

        UpdatePlayerMovement(player.position, player.velocity, dt);
        UpdateCameraFollow(camera, player.position, mouse, dt);
        UpdatePlayerRotation(player.rotation, player.position, camera, mouse, dt);
        UpdateBullets(bullets, dt);
        UpdatePlayerShooting(player, bullets, dt);

        BeginDrawing();
        BeginMode2D(camera);

        DrawBackground(camera, viewportSize);
        DrawBorderLines();
        DrawBullets(bullets);
        DrawPlayer(player);

        EndMode2D();
        EndDrawing();
    }
}