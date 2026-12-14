#include <array>
#include <cstdlib>
#include <iostream>
#include <optional>

#include "inc/enet.h"
#include "inc/networking.h"

struct ConnectedPlayer {
    PlayerId id = invalidPlayerId;
    std::optional<PlayerPose> pose;  // empty until first valid position arrives
};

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
    std::array<ConnectedPlayer, server::max_peers> players{};
    PlayerId nextPlayerId = 1;
    std::cout << "Listening on UDP port " << server::port << std::endl;

    PlayerSnapshot snapshot;
    snapshot.players.reserve(players.size());
    auto lastBroadcast = enet_time_get();
    ENetEvent event{};
    while (true) {
        // check the clock even under constant traffic and skip missed ticks after a stall
        const auto now = enet_time_get();
        const auto elapsed = now - lastBroadcast;
        if (elapsed >= positionIntervalMs) {
            lastBroadcast = now - elapsed % positionIntervalMs;
            snapshot.tick += elapsed / positionIntervalMs;
            snapshot.players.clear();
            for (const auto& player : players) {
                if (player.pose) snapshot.players.push_back({player.id, *player.pose});
            }
            if (server->connectedPeers && !BroadcastPlayerSnapshot(*server, snapshot)) {
                std::cerr << "Failed to broadcast player positions.\n";
            }
        }

        const auto waitMs = server->connectedPeers ? positionIntervalMs - (now - lastBroadcast)
                                                   : server::event_idle_timeout_ms;
        const int result = enet_host_service(server, &event, waitMs);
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
                players[event.peer->incomingPeerID] = {nextPlayerId, std::nullopt};
                std::cout << "Player " << nextPlayerId << " connected." << std::endl;
                ++nextPlayerId;
                break;
            }
            case ENET_EVENT_TYPE_DISCONNECT:
                [[fallthrough]];
            case ENET_EVENT_TYPE_DISCONNECT_TIMEOUT: {
                auto& player = players[event.peer->incomingPeerID];
                if (player.id != invalidPlayerId) {
                    std::cout << "Player " << player.id << " disconnected." << std::endl;
                    player = {};
                }
                break;
            }
            case ENET_EVENT_TYPE_RECEIVE: {
                auto& player = players[event.peer->incomingPeerID];
                PlayerPose pose;
                if (player.id != invalidPlayerId && event.channelID == 0 &&
                    ReadPlayerPosition(*event.packet, pose)) {
                    player.pose = pose;
                }
                enet_packet_destroy(event.packet);
                break;
            }
            case ENET_EVENT_TYPE_NONE:
                break;
        }
    }
}