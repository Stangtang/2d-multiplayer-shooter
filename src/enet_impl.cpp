#include <bit>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <utility>

#define ENET_IMPLEMENTATION
#include "inc/enet.h"
#include "inc/networking.h"
#include "inc/snapshot_buffer.h"
#include "inc/world.h"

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

ENetPeer* InitiateServerConnection(ENetHost& host, const ENetAddress& address, ColorIndex colorIndex) {
    return enet_host_connect(&host,
                             &address,
                             client::channels,
                             ConnectData(colorIndex));
}

// wire format uses a one-byte type and big-endian 32-bit values and never raw structs.
static constexpr std::uint8_t welcomeType = 1;
static constexpr std::uint8_t positionType = 2;
static constexpr std::uint8_t snapshotType = 3;
static constexpr std::uint8_t fireType = 4;
static constexpr std::size_t poseSize = 3 * sizeof(float);
static constexpr std::size_t welcomeSize = 2 + sizeof(PlayerId) + poseSize;
// type (1), player count (1), tick (4), bullet count (2)
static constexpr std::size_t snapshotHeaderSize = 8;
static constexpr std::size_t hitOffset = sizeof(PlayerId) + poseSize;
static constexpr std::size_t colorOffset = hitOffset + 1;
static constexpr std::size_t playerSize = colorOffset + sizeof(ColorIndex);
static constexpr std::size_t bulletSize = 2 * sizeof(std::uint32_t) + 4 * sizeof(float);
static_assert(server::max_peers <= 255);
static_assert(server::max_bullets <= 65535);

static void WriteUint32(std::uint8_t* data, const std::uint32_t value) {
    const std::uint32_t networkValue = ENET_HOST_TO_NET_32(value);
    std::memcpy(data, &networkValue, sizeof(networkValue));
}

static std::uint32_t ReadUint32(const std::uint8_t* data) {
    std::uint32_t networkValue;
    std::memcpy(&networkValue, data, sizeof(networkValue));
    return ENET_NET_TO_HOST_32(networkValue);
}

static bool SendPacket(ENetPeer& peer, const std::uint8_t* data, std::size_t size, enet_uint32 flags) {
    ENetPacket* packet = enet_packet_create(data, size, flags);
    if (!packet) return false;
    if (enet_peer_send(&peer, 0, packet) < 0) {
        enet_packet_destroy(packet);
        return false;
    }
    return true;  // ENet owns the queued packet
}

static void WritePose(std::uint8_t* data, const PlayerPose& pose) {
    WriteUint32(data, std::bit_cast<std::uint32_t>(pose.x));
    WriteUint32(data + 4, std::bit_cast<std::uint32_t>(pose.y));
    WriteUint32(data + 8, std::bit_cast<std::uint32_t>(pose.rotation));
}

static bool ReadPose(const std::uint8_t* data, PlayerPose& pose) {
    const float x = std::bit_cast<float>(ReadUint32(data));
    const float y = std::bit_cast<float>(ReadUint32(data + 4));
    const float rotation = std::bit_cast<float>(ReadUint32(data + 8));
    if (!std::isfinite(x) || !std::isfinite(y) || !std::isfinite(rotation) ||
        x < player::radius || x > map::width - player::radius ||
        y < player::radius || y > map::height - player::radius) {
        return false;
    }
    pose = {x, y, rotation};
    return true;
}

bool SendWelcome(ENetPeer& peer, const PlayerSpawn& spawn) {
    std::uint8_t data[welcomeSize] = {welcomeType, protocolVersion};
    WriteUint32(data + 2, spawn.id);
    WritePose(data + 2 + sizeof(PlayerId), spawn.pose);
    return SendPacket(peer, data, sizeof(data), ENET_PACKET_FLAG_RELIABLE);
}

static PlayerSpawn ReadWelcome(const ENetPacket& packet) {
    if (packet.dataLength != welcomeSize || packet.data[0] != welcomeType || packet.data[1] != protocolVersion) {
        return {};
    }
    PlayerSpawn spawn;
    spawn.id = ReadUint32(packet.data + 2);
    if (!ReadPose(packet.data + 2 + sizeof(PlayerId), spawn.pose)) return {};
    return spawn;
}

bool SendPlayerInput(ENetPeer& peer, const PlayerPose& pose, const bool fire) {
    // a click carries its own pose so it cannot race a dropped position update
    // ENet delivers each reliable request once and ordinary movement stays sequenced
    std::uint8_t data[1 + poseSize] = {fire ? fireType : positionType};
    WritePose(data + 1, pose);
    if (!SendPacket(peer, data, sizeof(data), fire ? ENET_PACKET_FLAG_RELIABLE : 0)) return false;
    enet_host_flush(peer.host);
    return true;
}

bool ReadPlayerInput(const ENetPacket& packet, PlayerPose& pose, bool& fire) {
    if (packet.dataLength != 1 + poseSize) return false;
    fire = packet.data[0] == fireType;
    return (fire || packet.data[0] == positionType) && ReadPose(packet.data + 1, pose);
}

static void WriteBullet(std::uint8_t* data, const NetworkBullet& shot) {
    WriteUint32(data, shot.id);
    WriteUint32(data + 4, shot.ownerId);
    WriteUint32(data + 8, std::bit_cast<std::uint32_t>(shot.x));
    WriteUint32(data + 12, std::bit_cast<std::uint32_t>(shot.y));
    WriteUint32(data + 16, std::bit_cast<std::uint32_t>(shot.dx));
    WriteUint32(data + 20, std::bit_cast<std::uint32_t>(shot.dy));
}

static NetworkBullet ReadBullet(const std::uint8_t* data) {
    return {ReadUint32(data), ReadUint32(data + 4),
            std::bit_cast<float>(ReadUint32(data + 8)), std::bit_cast<float>(ReadUint32(data + 12)),
            std::bit_cast<float>(ReadUint32(data + 16)), std::bit_cast<float>(ReadUint32(data + 20))};
}

bool BroadcastPlayerSnapshot(ENetHost& host, const PlayerSnapshot& snapshot) {
    const auto count = snapshot.players.size();
    const auto shots = snapshot.bullets.size();
    if (count > server::max_peers || shots > server::max_bullets) return false;
    const auto size = snapshotHeaderSize + count * playerSize + shots * bulletSize;
    // new snapshots supersede any missing fragments
    ENetPacket* packet = enet_packet_create(nullptr, size, ENET_PACKET_FLAG_UNRELIABLE_FRAGMENT);
    if (!packet) return false;
    packet->data[0] = snapshotType;
    packet->data[1] = static_cast<std::uint8_t>(count);
    WriteUint32(packet->data + 2, snapshot.tick);
    packet->data[6] = static_cast<std::uint8_t>(shots >> 8);
    packet->data[7] = static_cast<std::uint8_t>(shots);
    auto* record = packet->data + snapshotHeaderSize;
    for (const auto& player : snapshot.players) {
        WriteUint32(record, player.id);
        WritePose(record + sizeof(PlayerId), player.pose);
        record[hitOffset] = player.hit;
        record[colorOffset] = player.colorIndex;
        record += playerSize;
    }
    for (const auto& shot : snapshot.bullets) {
        WriteBullet(record, shot);
        record += bulletSize;
    }
    enet_host_broadcast(&host, 0, packet);  // ENet owns the packet, including when no peers remain.
    enet_host_flush(&host);
    return true;
}

static void ReadPlayerSnapshot(const ENetPacket& packet, SnapshotBuffer& snapshots) {
    if (packet.dataLength < snapshotHeaderSize || packet.data[0] != snapshotType) return;
    const std::size_t count = packet.data[1];
    const std::size_t shots = (packet.data[6] << 8) | packet.data[7];
    if (count > server::max_peers || shots > server::max_bullets ||
        packet.dataLength != snapshotHeaderSize + count * playerSize + shots * bulletSize) return;

    PlayerSnapshot incoming;
    incoming.tick = ReadUint32(packet.data + 2);
    incoming.players.reserve(count);
    const auto* record = packet.data + snapshotHeaderSize;
    for (std::size_t i = 0; i < count; ++i, record += playerSize) {
        const PlayerId id = ReadUint32(record);
        PlayerPose pose;
        if (id == invalidPlayerId || !ReadPose(record + sizeof(PlayerId), pose)) return;
        if (std::ranges::find(incoming.players, id, &NetworkPlayer::id) != incoming.players.end()) return;
        if (record[hitOffset] > 1 || record[colorOffset] >= playerColorCount) return;
        incoming.players.push_back({id, pose, record[hitOffset] != 0, record[colorOffset]});
    }
    incoming.bullets.reserve(shots);
    std::uint32_t previousId = 0;
    for (std::size_t i = 0; i < shots; ++i, record += bulletSize) {
        const auto shot = ReadBullet(record);
        const float lengthSq = shot.dx * shot.dx + shot.dy * shot.dy;
        if (shot.id <= previousId || !(shot.x >= 0 && shot.x <= map::width) ||
            !(shot.y >= 0 && shot.y <= map::height) || !std::isfinite(lengthSq) ||
            std::abs(lengthSq - 1.0f) > 0.001f) return;
        if (std::ranges::find(incoming.players, shot.ownerId, &NetworkPlayer::id) == incoming.players.end()) return;
        previousId = shot.id;
        incoming.bullets.push_back(shot);
    }
    // preserve every complete snapshot including multiple arrivals in one frame
    snapshots.Push(std::move(incoming));
}

PlayerSpawn WaitForServerConnection(ENetHost& host, ENetPeer& peer, const std::function<bool()>& keepWaiting) {
    // ENet connection and the server's welcome share one timeout
    const auto start = enet_time_get();
    bool connected = false;
    ENetEvent event{};
    for (;;) {
        const auto elapsed = enet_time_get() - start;
        if (elapsed >= client::connect_timeout_ms || !keepWaiting()) break;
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
            PlayerSpawn spawn;
            if (connected && event.peer == &peer && event.channelID == 0) spawn = ReadWelcome(*event.packet);
            enet_packet_destroy(event.packet);
            if (spawn.id != invalidPlayerId) {
                enet_host_flush(&host);  // acknowledge the welcome
                return spawn;
            }
        }
        break;
    }

    if (connected) {
        DisconnectFromServer(peer);
    } else {
        enet_peer_reset(&peer);
    }
    return {};
}

bool ServiceClientNetwork(ENetHost& host, SnapshotBuffer& snapshots) {
    ENetEvent event{};
    for (;;) {
        const int result = enet_host_service(&host, &event, 0);
        if (result <= 0) return result == 0 && !snapshots.TimedOut();
        if (event.type == ENET_EVENT_TYPE_DISCONNECT ||
            event.type == ENET_EVENT_TYPE_DISCONNECT_TIMEOUT) {
            return false;
        }
        if (event.type == ENET_EVENT_TYPE_RECEIVE) {
            if (event.channelID == 0) ReadPlayerSnapshot(*event.packet, snapshots);
            enet_packet_destroy(event.packet);
        }
    }
}

void DisconnectFromServer(ENetPeer& peer) {
    if (peer.state == ENET_PEER_STATE_DISCONNECTED) return;
    enet_peer_disconnect(&peer, 0);
    // give the server a bounded chance to acknowledge a normal window close
    const auto start = enet_time_get();
    ENetEvent event{};
    while (peer.state != ENET_PEER_STATE_DISCONNECTED) {
        const auto elapsed = enet_time_get() - start;
        if (elapsed >= 250 || enet_host_service(peer.host, &event, 250 - elapsed) <= 0) break;
        if (event.type == ENET_EVENT_TYPE_RECEIVE) enet_packet_destroy(event.packet);
    }
    enet_peer_reset(&peer);
}