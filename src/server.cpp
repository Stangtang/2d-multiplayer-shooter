#include <array>
#include <cstdlib>
#include <iostream>

#include "inc/enet.h"
#include "inc/networking.h"

int main() {
    if (!InitializeENet()) {
        std::cerr << logMessages::enetInitializationFailed << '\n';
        std::exit(EXIT_FAILURE);
    }

    ENetHost* server = CreateServerHost();
    if (!server) {
        std::cerr << logMessages::serverHostCreationFailed << '\n';
        std::exit(EXIT_FAILURE);
    }

    // assign fresh ID each time a slot connects (ENet reuses peer slots)
    std::array<PlayerId, server::max_peers> playerIds{};
    PlayerId nextPlayerId = 1;
    std::cout << "Listening on UDP port " << server::port << std::endl;

    ENetEvent event{};
    while (true) {
        const int result = enet_host_service(server, &event, server::event_idle_timeout_ms);
        if (result < 0) {
            std::cerr << "Failed to service the ENet server.\n";
            return EXIT_FAILURE;
        }
        if (result == 0) continue;

        switch (event.type) {
            case ENET_EVENT_TYPE_CONNECT: {
                if (nextPlayerId == invalidPlayerId || !SendPlayerId(*event.peer, nextPlayerId)) {
                    std::cerr << "Unable to assign a player ID.\n";
                    enet_peer_disconnect_now(event.peer, 0);
                    break;
                }
                playerIds[event.peer->incomingPeerID] = nextPlayerId;
                std::cout << "Player " << nextPlayerId << " connected." << std::endl;
                ++nextPlayerId;
                break;
            }
            case ENET_EVENT_TYPE_DISCONNECT:
                [[fallthrough]];
            case ENET_EVENT_TYPE_DISCONNECT_TIMEOUT: {
                PlayerId& id = playerIds[event.peer->incomingPeerID];
                if (id != invalidPlayerId) {
                    std::cout << "Player " << id << " disconnected." << std::endl;
                    id = invalidPlayerId;
                }
                break;
            }
            case ENET_EVENT_TYPE_RECEIVE:
                // clients do not send gameplay messages yet
                enet_packet_destroy(event.packet);
                break;
            case ENET_EVENT_TYPE_NONE:
                break;
        }
    }
}