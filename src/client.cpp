#include <cstdlib>

#include "inc/graphics.h"
#include "inc/networking.h"
#include "raylib.h"

int main() {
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

    InitializeRaylib();

    while (!WindowShouldClose()) {  // run loop until user presses ESCAPE or Close button on the window
        BeginDrawing();

        ClearBackground(BLACK);

        DrawText("Hello Raylib", 200, 200, 20, WHITE);

        EndDrawing();
    }

    std::exit(EXIT_SUCCESS);
}