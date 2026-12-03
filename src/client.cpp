#include <cstdlib>

#include "game.cpp"
#include "inc/networking.h"
#include "raylib.h"

// returns the ENet client host after it connects to the server
static ENetHost* InitializeNetworking() {
    if (!InitializeENet()) {
        TraceLog(LOG_FATAL, logMessages::enetInitializationFailed);
        // with LOG_FATAL, std::exit(EXIT_FAILURE) is automatically invoked
    }

    ENetHost* client = CreateClientHost();
    if (!client) {
        TraceLog(LOG_FATAL, logMessages::clientHostCreationFailed);
    }

    const ENetAddress* address = ResolveServerAddress();
    if (!address) {
        TraceLog(LOG_FATAL, logMessages::serverAddressResolutionFailed);
    }

    ENetPeer* peer = InitiateServerConnection(*client, *address);
    if (!peer) {
        TraceLog(LOG_FATAL, logMessages::serverConnectionInitializationFailed);
    }

    if (!WaitForServerConnection(*client, *peer)) {
        TraceLog(LOG_FATAL, logMessages::serverConnectionFailed);
    }
    TraceLog(LOG_INFO, logMessages::serverConnectionSucceeded);

    return client;
}

int main() {
    // ENetHost* client = InitializeNetworking();
    InitializeRaylib();

    Vector2 playerPosition = {window::width / 2.0f, window::height / 2.0f};
    Vector2 playerVelocity = {0.0f, 0.0f};

    while (!WindowShouldClose()) {  // run loop until user presses ESCAPE or Close button on the window
        const float dt = GetFrameTime();

        HandleMovement(playerPosition, playerVelocity, dt);

        BeginDrawing();

        for (int row = 0, y = 0; y < window::height; ++row, y += game::tileSize) {
            for (int col = 0, x = 0; x < window::width; ++col, x += game::tileSize) {
                Color color = (row + col) % 2 == 0 ? WHITE : LIGHTGRAY;
                DrawRectangle(x, y, game::tileSize, game::tileSize, color);
            }
        }

        DrawCircleV(playerPosition, game::playerRadius, RED);

        EndDrawing();
    }

    std::exit(EXIT_SUCCESS);
}