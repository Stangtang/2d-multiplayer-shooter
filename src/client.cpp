#include "game.cpp"
#include "inc/networking.h"
#include "raylib.h"

static PlayerId InitializeNetworking(ENetHost*& client, ENetPeer*& peer) {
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

    for (int attempt = 0; attempt <= client::serverConnectionRetries; ++attempt) {
        if (attempt > 0) {
            TraceLog(LOG_WARNING, "%s Retrying... (%d)", logMessages::serverConnectionFailed, attempt);
        }
        peer = InitiateServerConnection(*client, *address);
        if (!peer) {
            TraceLog(LOG_FATAL, logMessages::serverConnectionInitializationFailed);
        }

        const PlayerId id = WaitForServerConnection(*client, *peer);
        if (id != invalidPlayerId) {
            TraceLog(LOG_INFO, "%s Player ID %u.", logMessages::serverConnectionSucceeded, static_cast<unsigned>(id));
            return id;
        }
    }
    TraceLog(LOG_FATAL, logMessages::serverConnectionFailed);
    std::exit(EXIT_FAILURE);
}

int main() {
    ENetHost* client;
    static ENetPeer* peer;
    const PlayerId playerId = InitializeNetworking(client, peer);
    std::atexit([] { DisconnectFromServer(*peer); });

    InitializeRaylib();

    Player player = CreatePlayer(playerId);
    SetWindowTitle(TextFormat("%s - Player %u", window::title, static_cast<unsigned>(player.id)));

    const Vector2 viewportSize{static_cast<float>(GetRenderWidth()), static_cast<float>(GetRenderHeight())};
    Camera2D camera = CreateCamera(player.position, viewportSize);

    while (!WindowShouldClose()) {  // run loop until user presses Escape or clicks the close button on the window
        if (!ServiceClientNetwork(*client)) {
            TraceLog(LOG_WARNING, "Lost connection to the ENet server.");
            break;
        }

        const float dt = GetFrameTime();
        const Vector2 mouse = GetMouseViewportPosition(viewportSize);

        UpdatePlayerMovement(player.position, player.velocity, dt);
        UpdateCameraFollow(camera, player.position, mouse, dt);
        UpdatePlayerRotation(player.rotation, player.position, camera, mouse, dt);
        UpdateBullets(player.bullets, dt);
        UpdatePlayerShooting(player, player.bullets, dt);

        BeginDrawing();
        BeginMode2D(camera);

        DrawBackground(camera, viewportSize);
        DrawBorderLines();
        DrawBullets(player.bullets);
        DrawPlayer(player);

        EndMode2D();
        EndDrawing();
    }
}