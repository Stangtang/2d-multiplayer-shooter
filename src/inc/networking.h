// separate enet.h from raylib.h due to name collisions on Windows

#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <string_view>

// avoid name collisions
using ENetAddress = struct _ENetAddress;
using ENetHost = struct _ENetHost;
using ENetPeer = struct _ENetPeer;

// functions automatically register a cleanup callback with std::atexit
bool InitializeENet();
ENetHost* CreateServerHost();
ENetHost* CreateClientHost();
const ENetAddress* ResolveServerAddress();
ENetPeer* InitiateServerConnection(ENetHost& host, const ENetAddress& address);
bool WaitForServerConnection(ENetHost& host, ENetPeer& peer);

namespace server {
inline constexpr const char* host_name = "127.0.0.1";
inline constexpr std::uint16_t port = 9999;
inline constexpr std::size_t max_peers = 32;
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
    std::size_t pos = 0;

    for (auto part : std::array{prefix, hostname, suffix}) {
        for (char ch : part) {
            text[pos++] = ch;
        }
    }

    return text;
}();
inline constexpr const char* serverAddressResolutionFailed = serverAddressResolutionFailedText.data();  // was this really necessary? Also, is this the best way to do this?
inline constexpr const char* serverConnectionInitializationFailed = "No available peers for initiating an ENet connection.";
inline constexpr const char* serverConnectionFailed = "Failed to connect to the ENet server.";
inline constexpr const char* serverConnectionSucceeded = "Successfully connected to the ENet server.";
}  // namespace logMessages
