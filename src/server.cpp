#include <cstdlib>
#include <iostream>

#include "inc/enet.h"
#include "inc/server_world.h"

static void RemovePlayer(server::World& world, ENetPeer& peer) {
    const auto slot = peer.incomingPeerID;
    const PlayerId id = world.Player(slot).id;
    if (id == invalidPlayerId) return;
    world.Leave(slot);
    std::cout << "Player " << id << " disconnected." << std::endl;
}

int main() {
    if (!InitializeENet()) {
        std::cerr << logMessages::enetInitializationFailed << '\n';
        return EXIT_FAILURE;
    }

    ENetHost* host = CreateServerHost();
    if (!host) {
        std::cerr << logMessages::serverHostCreationFailed << '\n';
        return EXIT_FAILURE;
    }

    server::World world;
    PlayerId nextPlayerId = 1;
    std::cout << "Listening on UDP port " << server::port << std::endl;

    PlayerSnapshot snapshot;
    snapshot.players.reserve(server::max_peers);
    auto lastUpdate = enet_time_get();
    // integer accumulation keeps 60 Hz exact despite millisecond clock resolution
    std::uint32_t accumulated = 0;
    constexpr auto stepsPerSnapshot = server::simulationHz * positionIntervalMs / 1000;
    static_assert(stepsPerSnapshot > 0 && server::simulationHz * positionIntervalMs % 1000 == 0);
    std::uint32_t steps = 0;
    ENetEvent event{};
    while (true) {
        const auto now = enet_time_get();
        const auto elapsed = now - lastUpdate;
        lastUpdate = now;
        auto waitMs = server::event_idle_timeout_ms;
        if (host->connectedPeers) {
            // bound catch-up after a long stall
            // two seconds exceeds a map crossing
            accumulated += std::min<enet_uint32>(elapsed, 2000) * server::simulationHz;
            if (accumulated >= 1000) {
                for (std::size_t slot = 0; slot < server::max_peers; ++slot) {
                    const auto& p = world.Player(slot);
                    if (p.id != invalidPlayerId && now - p.lastInputMs >= connectionTimeoutMs) {
                        RemovePlayer(world, host->peers[slot]);
                        enet_peer_disconnect_now(&host->peers[slot], 0);
                    }
                }
            }
            while (accumulated >= 1000) {
                accumulated -= 1000;
                world.Step();
                ++steps;
            }
            if (steps >= stepsPerSnapshot) {
                snapshot.tick += steps / stepsPerSnapshot;
                steps %= stepsPerSnapshot;
                world.FillSnapshot(snapshot);
                if (!BroadcastPlayerSnapshot(*host, snapshot)) {
                    std::cerr << "Failed to broadcast world snapshot.\n";
                }
            }
            waitMs = (1000 - accumulated + server::simulationHz - 1) / server::simulationHz;
        } else {
            accumulated = steps = 0;
        }

        const int result = enet_host_service(host, &event, waitMs);
        if (result < 0) {
            std::cerr << "Failed to service the ENet server.\n";
            return EXIT_FAILURE;
        }
        if (result == 0) continue;

        switch (event.type) {
            case ENET_EVENT_TYPE_CONNECT: {
                const ColorIndex colorIndex = static_cast<ColorIndex>(event.data);
                if (event.data != ConnectData(colorIndex) || colorIndex >= playerColorCount ||
                    nextPlayerId == invalidPlayerId) {
                    std::cerr << "Incompatible client or unable to assign a player ID.\n";
                    enet_peer_disconnect_now(event.peer, 0);
                    break;
                }
                const auto slot = event.peer->incomingPeerID;
                const auto spawn = world.Join(slot, nextPlayerId, colorIndex, enet_time_get());
                if (spawn.id == invalidPlayerId || !SendWelcome(*event.peer, spawn)) {
                    world.Leave(slot);
                    std::cerr << "Unable to assign or send a spawn position.\n";
                    enet_peer_disconnect_now(event.peer, 0);
                    break;
                }
                if (host->connectedPeers == 1) lastUpdate = enet_time_get();
                std::cout << "Player " << nextPlayerId << " connected." << std::endl;
                ++nextPlayerId;
                break;
            }
            case ENET_EVENT_TYPE_DISCONNECT:
            case ENET_EVENT_TYPE_DISCONNECT_TIMEOUT:
                RemovePlayer(world, *event.peer);
                break;
            case ENET_EVENT_TYPE_RECEIVE: {
                PlayerPose pose;
                bool fire;
                if (event.channelID == 0 && ReadPlayerInput(*event.packet, pose, fire)) {
                    world.Input(event.peer->incomingPeerID, pose, fire, enet_time_get());
                }
                enet_packet_destroy(event.packet);
                break;
            }
            case ENET_EVENT_TYPE_NONE:
                break;
        }
    }
}