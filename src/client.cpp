#include "game.cpp"
#include "inc/networking.h"
#include "inc/snapshot_buffer.h"
#include "raylib.h"

static PlayerId InitializeNetworking(ENetHost*& client, ENetPeer*& peer, ColorIndex colorIndex) {
    if (!InitializeENet()) {
        TraceLog(LOG_FATAL, logMessages::enetInitializationFailed);
        // with LOG_FATAL, std::exit(EXIT_FAILURE) is automatically invoked
    }

    client = CreateClientHost();
    if (!client) {
        TraceLog(LOG_FATAL, logMessages::clientHostCreationFailed);
    }

    const ENetAddress* address = ResolveServerAddress();
    if (!address) {
        TraceLog(LOG_FATAL, logMessages::serverAddressResolutionFailed);
    }

    bool cancelled = false;
    const auto keepWaiting = [&] {
        cancelled = WindowShouldClose();
        if (!cancelled) colorPicker::DrawConnecting(player::colors[colorIndex].color);
        return !cancelled;
    };
    for (int attempt = 0; attempt <= client::serverConnectionRetries; ++attempt) {
        if (attempt > 0) {
            TraceLog(LOG_WARNING, "%s Retrying... (%d)", logMessages::serverConnectionFailed, attempt);
        }
        peer = InitiateServerConnection(*client, *address, colorIndex);
        if (!peer) {
            TraceLog(LOG_FATAL, logMessages::serverConnectionInitializationFailed);
        }

        const PlayerId id = WaitForServerConnection(*client, *peer, keepWaiting);
        if (cancelled) return invalidPlayerId;
        if (id != invalidPlayerId) {
            TraceLog(LOG_INFO, "%s Player ID %u.", logMessages::serverConnectionSucceeded, static_cast<unsigned>(id));
            return id;
        }
    }
    TraceLog(LOG_FATAL, logMessages::serverConnectionFailed);
    std::exit(EXIT_FAILURE);
}

static void LogSnapshot(const PlayerSnapshot& snapshot) {
    TraceLog(LOG_INFO, "Server snapshot %u (%u players)", static_cast<unsigned>(snapshot.tick),
             static_cast<unsigned>(snapshot.players.size()));
    for (const auto& player : snapshot.players) {
        TraceLog(LOG_INFO, "Player %u  x=%.2f  y=%.2f  rotation=%.3f%s",
                 static_cast<unsigned>(player.id), player.pose.x, player.pose.y, player.pose.rotation,
                 player.hit ? "  HIT" : "");
    }
    for (const auto& shot : snapshot.bullets) {
        TraceLog(LOG_INFO, "Bullet %u  owner=%u  x=%.2f  y=%.2f", static_cast<unsigned>(shot.id),
                 static_cast<unsigned>(shot.ownerId), shot.x, shot.y);
    }
}

int main() {
    InitializeRaylib();
    const auto choice = colorPicker::ChoosePlayerColor();
    if (!choice) return 0;  // closed the picker before joining
    const Color color = player::colors[*choice].color;
    SetPlayerIcon(color);

    ENetHost* client;
    static ENetPeer* peer;
    const PlayerId playerId = InitializeNetworking(client, peer, *choice);
    if (playerId == invalidPlayerId) return 0;
    std::atexit([] { DisconnectFromServer(*peer); });

    Player player = CreatePlayer(playerId, color);
    SnapshotBuffer snapshots;
    constexpr float sendInterval = positionIntervalMs / 1000.0f;
    float sendTimer = sendInterval;  // send the initial position on the first frame
    SetWindowTitle(TextFormat("%s - Player %u", window::title, static_cast<unsigned>(player.id)));

    const Vector2 viewportSize{static_cast<float>(GetRenderWidth()), static_cast<float>(GetRenderHeight())};
    Camera2D camera = CreateCamera(player.position, viewportSize);

    while (!WindowShouldClose()) {  // run loop until user presses Escape or clicks the close button on the window
        const float dt = GetFrameTime();
        snapshots.Advance(dt);
        if (!ServiceClientNetwork(*client, snapshots)) {
            TraceLog(LOG_WARNING, "Lost connection to the ENet server.");
            break;
        }

        const Vector2 mouse = GetMouseViewportPosition(viewportSize);

        UpdatePlayerMovement(player.position, player.velocity, dt);
        UpdateCameraFollow(camera, player.position, mouse, dt);
        UpdatePlayerRotation(player.rotation, player.position, camera, mouse, dt);

        sendTimer += dt;
        const bool fire = RequestShot(player, dt);
        if (fire || sendTimer >= sendInterval) {
            if (sendTimer >= sendInterval) sendTimer = std::fmod(sendTimer, sendInterval);
            if (!SendPlayerInput(*peer, {player.position.x, player.position.y, player.rotation}, fire)) {
                TraceLog(LOG_WARNING, "Failed to send player input.");
            }
        }
        if (IsKeyPressed(controls::logSnapshot)) LogSnapshot(snapshots.Latest());

        BeginDrawing();
        BeginMode2D(camera);

        DrawBackground(camera, viewportSize);
        DrawBorderLines();
        for (const auto& remote : snapshots.Latest().players) {
            if (remote.id == player.id) continue;
            DrawRemotePlayer(remote, snapshots.Sample(remote), snapshots.WasHit(remote.id));
        }
        for (const auto& shot : snapshots.Playback().bullets) {
            // disconnect takes effect immediately even with older frames buffered
            const auto& players = snapshots.Latest().players;
            if (std::ranges::find(players, shot.ownerId, &NetworkPlayer::id) != players.end()) {
                DrawBullet(snapshots.Sample(shot));
            }
        }
        DrawPlayer(player.position, player.rotation, snapshots.WasHit(player.id) ? hitColor : player.color);

        EndMode2D();
        EndDrawing();
    }
}