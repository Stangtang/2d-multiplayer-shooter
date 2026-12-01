#include <cstdlib>

#define ENET_IMPLEMENTATION
#include "inc/enet.h"  // IWYU pragma: keep
#include "inc/networking.h"

// return true on success and false on failure
bool InitializeENet() {
    if (enet_initialize() != 0) {  // init failed
        return false;
    }

    if (std::atexit(enet_deinitialize) == 0) {  // registration successful
        return true;
    }

    // registration unsuccessful
    enet_deinitialize();
    return false;
}

// return ptr to host on success and nullptr on failure
ENetHost* CreateClientHost() {
    static ENetHost* host = nullptr;  // initialized once on first call, keeps value between calls

    if (host) {  // host already created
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

    if (std::atexit([] { enet_host_destroy(host); }) != 0) {  // registration failed
        enet_host_destroy(host);
        return nullptr;
    }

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

    if (std::atexit([] { enet_host_destroy(host); }) != 0) {
        enet_host_destroy(host);
        host = nullptr;
    }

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

bool WaitForServerConnection(ENetHost& host, ENetPeer& peer) {
    ENetEvent event{};
    if (enet_host_service(&host, &event, client::connect_timeout_ms) > 0 &&
        event.type == ENET_EVENT_TYPE_CONNECT &&
        event.peer == &peer) {
        return true;
    }

    enet_peer_reset(&peer);
    return false;
}
