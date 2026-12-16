// separate enet.h from raylib.h due to name collisions on Windows

#pragma once

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <ranges>
#include <string_view>
#include <vector>

// avoid name collisions
using ENetAddress = struct _ENetAddress;
using ENetHost = struct _ENetHost;
using ENetPeer = struct _ENetPeer;
using ENetPacket = struct _ENetPacket;

using PlayerId = std::uint32_t;
using ColorIndex = std::uint8_t;
inline constexpr int playerColorCount = 12;
inline constexpr PlayerId invalidPlayerId = 0;
inline constexpr std::uint32_t positionIntervalMs = 50;  // 20 updates per second
inline constexpr std::uint8_t protocolVersion = 4;
inline constexpr std::uint32_t connectionTimeoutMs = 5000;

// ENet passes this 32-bit value to the server on connect
// the low byte is the color
inline constexpr std::uint32_t ConnectData(ColorIndex colorIndex) {
    return (std::uint32_t{protocolVersion} << 8) | colorIndex;
}

struct PlayerPose {
    float x;
    float y;
    float rotation;
};

struct PlayerSpawn {
    PlayerId id = invalidPlayerId;
    PlayerPose pose{};
};

struct NetworkPlayer {
    PlayerId id;
    PlayerPose pose;
    bool hit = false;
    ColorIndex colorIndex = 0;
};

struct NetworkBullet {
    std::uint32_t id;
    PlayerId ownerId;
    float x, y;
    float dx, dy;  // unit direction
};

struct PlayerSnapshot {
    std::uint32_t tick = 0;
    std::vector<NetworkPlayer> players;
    std::vector<NetworkBullet> bullets;
};

class SnapshotBuffer;

// functions automatically register a cleanup callback with std::atexit
bool InitializeENet();
ENetHost* CreateServerHost();
ENetHost* CreateClientHost();

bool SendWelcome(ENetPeer& peer, const PlayerSpawn& spawn);
bool ReadPlayerInput(const ENetPacket& packet, PlayerPose& pose, bool& fire);
bool BroadcastPlayerSnapshot(ENetHost& host, const PlayerSnapshot& snapshot);

const ENetAddress* ResolveServerAddress();
ENetPeer* InitiateServerConnection(ENetHost& host, const ENetAddress& address, ColorIndex colorIndex);
PlayerSpawn WaitForServerConnection(ENetHost& host, ENetPeer& peer, const std::function<bool()>& keepWaiting);
bool SendPlayerInput(ENetPeer& peer, const PlayerPose& pose, bool fire);
bool ServiceClientNetwork(ENetHost& host, SnapshotBuffer& snapshots);
void DisconnectFromServer(ENetPeer& peer);

namespace server {
inline constexpr const char* host_name = "127.0.0.1";
inline constexpr std::uint16_t port = 9999;
inline constexpr std::size_t max_peers = 8;
inline constexpr std::size_t max_bullets = max_peers * 16;
inline constexpr std::size_t channels = 1;
inline constexpr std::uint32_t incoming_bandwidth = 0;
inline constexpr std::uint32_t outgoing_bandwidth = 0;
inline constexpr std::uint32_t event_idle_timeout_ms = 1000;
}  // namespace server

namespace client {
inline constexpr std::size_t outgoing_connections = 1;
inline constexpr std::size_t channels = 1;
inline constexpr std::uint32_t incoming_bandwidth = 0;
inline constexpr std::uint32_t outgoing_bandwidth = 0;
inline constexpr std::uint8_t serverConnectionRetries = 2;
inline constexpr std::uint32_t connect_timeout_ms = 5000;
}  // namespace client

namespace logMessages {
inline constexpr const char* enetInitializationFailed = "An error occurred while initializing ENet.";
inline constexpr const char* serverHostCreationFailed = "An error occurred while trying to create an ENet server host.";
inline constexpr const char* clientHostCreationFailed = "An error occurred while trying to create an ENet client host.";
inline constexpr auto serverAddressResolutionFailedText = [] {
    constexpr std::string_view prefix = "Failed to resolve server hostname '";
    constexpr std::string_view hostname = server::host_name;
    constexpr std::string_view suffix = "'.";
    std::array<char, prefix.size() + hostname.size() + suffix.size() + 1> text{};
    std::ranges::copy(std::array{prefix, hostname, suffix} | std::views::join, text.begin());
    return text;
}();
inline constexpr const char* serverAddressResolutionFailed = serverAddressResolutionFailedText.data();
inline constexpr const char* serverConnectionInitializationFailed = "No available peers for initiating an ENet connection.";
inline constexpr const char* serverConnectionFailed = "Failed to connect to the ENet server.";
inline constexpr const char* serverConnectionSucceeded = "Successfully connected to the ENet server.";
}  // namespace logMessages