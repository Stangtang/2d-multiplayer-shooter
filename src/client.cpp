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
    ENetHost* client = InitializeNetworking();

    InitializeRaylib();

    while (!WindowShouldClose()) {  // run loop until user presses ESCAPE or Close button on the window
        BeginDrawing();

        ClearBackground(BLACK);

        DrawText("Hello Raylib", 200, 200, 20, WHITE);

        EndDrawing();
    }

    std::exit(EXIT_SUCCESS);
}