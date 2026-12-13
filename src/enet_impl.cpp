#include <cstdlib>
#include <cstring>

#define ENET_IMPLEMENTATION
#include "inc/enet.h"
#include "inc/networking.h"

// return true on success and false on failure
bool InitializeENet() {
    if (enet_initialize() != 0) {  // init failed
        return false;
    }

    std::atexit(enet_deinitialize);
    return true;
}

// return ptr to host on success and nullptr on failure
ENetHost* CreateClientHost() {
    static ENetHost* host = nullptr;
    if (host) {
        return host;
    }

    host = enet_host_create(nullptr,  // create client host and not server host
                            client::outgoing_connections,
                            client::channels,
                            client::incoming_bandwidth,
                            client::outgoing_bandwidth);

    if (!host) {
        return nullptr;
    }

    std::atexit([] { enet_host_destroy(host); });
    return host;
}

ENetHost* CreateServerHost() {
    static ENetHost* host = nullptr;
    if (host) {
        return host;
    }

    ENetAddress address{};
    address.host = ENET_HOST_ANY;
    address.port = server::port;

    host = enet_host_create(&address,
                            server::max_peers,
                            server::channels,
                            server::incoming_bandwidth,
                            server::outgoing_bandwidth);

    if (!host) {
        return nullptr;
    }

    std::atexit([] { enet_host_destroy(host); });
    return host;
}

const ENetAddress* ResolveServerAddress() {
    static ENetAddress address{};
    address.port = server::port;
    if (enet_address_set_host(&address, server::host_name) != 0) {
        return nullptr;
    }
    return &address;
}

ENetPeer* InitiateServerConnection(ENetHost& host, const ENetAddress& address) {
    return enet_host_connect(&host,
                             &address,
                             client::channels,
                             0);  // send no data upon connection
}

// one byte for the message type, then 32-bit ID in network byte order
static constexpr std::uint8_t welcomeType = 1;
static constexpr std::size_t welcomeSize = 1 + sizeof(PlayerId);

bool SendPlayerId(ENetPeer& peer, const PlayerId id) {
    std::uint8_t data[welcomeSize] = {welcomeType};
    const PlayerId networkId = ENET_HOST_TO_NET_32(id);
    std::memcpy(data + 1, &networkId, sizeof(networkId));

    ENetPacket* packet = enet_packet_create(data, sizeof(data), ENET_PACKET_FLAG_RELIABLE);
    if (!packet) return false;
    if (enet_peer_send(&peer, 0, packet) < 0) {
        enet_packet_destroy(packet);
        return false;
    }
    return true;  // ENet owns the queued packet
}

static PlayerId ReadPlayerId(const ENetPacket& packet) {
    if (packet.dataLength != welcomeSize || packet.data[0] != welcomeType) {
        return invalidPlayerId;
    }
    PlayerId networkId;
    std::memcpy(&networkId, packet.data + 1, sizeof(networkId));
    return ENET_NET_TO_HOST_32(networkId);
}

PlayerId WaitForServerConnection(ENetHost& host, ENetPeer& peer) {
    // ENet connection and the server's welcome share one timeout
    const auto start = enet_time_get();
    bool connected = false;
    ENetEvent event{};
    for (;;) {
        const auto elapsed = enet_time_get() - start;
        if (elapsed >= client::connect_timeout_ms) break;
        // give ENet time to retransmit even when the first request got no reply
        const auto wait = std::min<enet_uint32>(100, client::connect_timeout_ms - elapsed);
        const int result = enet_host_service(&host, &event, wait);
        if (result < 0) break;
        if (result == 0) continue;

        if (event.type == ENET_EVENT_TYPE_CONNECT && event.peer == &peer) {
            connected = true;
            continue;
        }
        if (event.type == ENET_EVENT_TYPE_RECEIVE) {
            const PlayerId id = connected && event.peer == &peer && event.channelID == 0
                                    ? ReadPlayerId(*event.packet)
                                    : invalidPlayerId;
            enet_packet_destroy(event.packet);
            if (id != invalidPlayerId) {
                enet_host_flush(&host);  // acknowledge before window initialization
                return id;
            }
        }
        break;
    }

    if (connected) {
        DisconnectFromServer(peer);
    } else {
        enet_peer_reset(&peer);
    }
    return invalidPlayerId;
}

bool ServiceClientNetwork(ENetHost& host) {
    ENetEvent event{};
    for (;;) {
        const int result = enet_host_service(&host, &event, 0);
        if (result <= 0) return result == 0;
        if (event.type == ENET_EVENT_TYPE_DISCONNECT ||
            event.type == ENET_EVENT_TYPE_DISCONNECT_TIMEOUT) {
            return false;
        }
        if (event.type == ENET_EVENT_TYPE_RECEIVE) {
            // no gameplay messages defined yet
            enet_packet_destroy(event.packet);
        }
    }
}

void DisconnectFromServer(ENetPeer& peer) {
    enet_peer_disconnect_now(&peer, 0);
}