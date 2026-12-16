#pragma once

#include <array>
#include <cmath>
#include <numbers>
#include <optional>
#include <random>

#include "networking.h"
#include "world.h"

namespace server {
inline constexpr std::uint32_t simulationHz = 60;
inline constexpr std::uint32_t cooldownTicks = (bullet::cooldownMs * simulationHz + 999) / 1000;
inline constexpr std::uint32_t flashTicks = simulationHz / 5;  // 200 ms

struct ConnectedPlayer {
    PlayerId id = invalidPlayerId;
    ColorIndex colorIndex = 0;
    std::optional<PlayerPose> pose;
    std::uint32_t lastInputMs = 0;
    std::uint32_t cooldown = 0;
    std::uint32_t hitTicks = 0;
    std::optional<PlayerPose> pendingShot;
};

class World {
   public:
    const ConnectedPlayer& Player(std::size_t slot) const { return players[slot]; }

    PlayerSpawn Join(std::size_t slot, PlayerId id, ColorIndex colorIndex, std::uint32_t now) {
        Leave(slot);
        auto& p = players[slot];
        // reserve the position before another join
        p.pose = FindSpawn();
        if (!p.pose) return {};
        p.id = id;
        p.colorIndex = colorIndex;
        p.lastInputMs = now;
        return {id, *p.pose};
    }

    void Leave(std::size_t slot) {
        const PlayerId id = players[slot].id;
        if (id == invalidPlayerId) return;
        players[slot] = {};
        std::erase_if(bullets, [id](const auto& shot) { return shot.ownerId == id; });
    }

    void Input(std::size_t slot, const PlayerPose& pose, bool fire, std::uint32_t now) {
        auto& p = players[slot];
        if (p.id == invalidPlayerId) return;
        p.pose = pose;
        p.lastInputMs = now;
        // allow a request a tick or two early for jitter, but never fire early
        if (fire && p.cooldown <= 2 && !p.pendingShot) p.pendingShot = pose;
    }

    void Step() {
        for (auto& p : players) {
            if (p.hitTicks) --p.hitTicks;
            if (p.cooldown) --p.cooldown;
            if (p.pendingShot && !p.cooldown) {
                Spawn(p.id, *p.pendingShot);
                p.pendingShot.reset();
                p.cooldown = cooldownTicks;
            }
        }
        // compact in place while preserving ID order for interpolation
        std::size_t live = 0;
        for (auto& shot : bullets) {
            if (!Advance(shot)) bullets[live++] = shot;
        }
        bullets.resize(live);
    }

    void FillSnapshot(PlayerSnapshot& snapshot) const {
        snapshot.players.clear();
        for (const auto& p : players) {
            if (p.pose) snapshot.players.push_back({p.id, *p.pose, p.hitTicks > 0, p.colorIndex});
        }
        snapshot.bullets = bullets;
    }

   private:
    std::array<ConnectedPlayer, max_peers> players{};
    std::mt19937 rng{std::random_device{}()};
    std::vector<NetworkBullet> bullets;
    std::uint32_t nextBulletId = 1;

    std::optional<PlayerPose> FindSpawn() {
        constexpr float radius = player::radius;
        constexpr float diameter = 2.0f * radius;
        const auto isFree = [this](float x, float y) {
            for (const auto& p : players) {
                if (!p.pose) continue;
                const float dx = x - p.pose->x;
                const float dy = y - p.pose->y;
                if (dx * dx + dy * dy < diameter * diameter) return false;
            }
            return true;
        };

        std::uniform_real_distribution<float> pickX(radius, map::width - radius);
        std::uniform_real_distribution<float> pickY(radius, map::height - radius);
        std::uniform_real_distribution<float> pickAngle(0.0f, 2.0f * std::numbers::pi_v<float>);
        const float rotation = pickAngle(rng);
        for (int attempt = 0; attempt < 16; ++attempt) {
            const float x = pickX(rng);
            const float y = pickY(rng);
            if (isFree(x, y)) return PlayerPose{x, y, rotation};
        }

        // bound the search even if all random candidates are occupied
        for (float y = radius; y <= map::height - radius; y += diameter) {
            for (float x = radius; x <= map::width - radius; x += diameter) {
                if (isFree(x, y)) return PlayerPose{x, y, rotation};
            }
        }
        return std::nullopt;
    }

    static bool InsideMap(const NetworkBullet& shot) {
        const float halfWidth = std::abs(shot.dx) * bullet::capOffset + bullet::radius;
        const float halfHeight = std::abs(shot.dy) * bullet::capOffset + bullet::radius;
        return shot.x >= halfWidth && shot.x <= map::width - halfWidth &&
               shot.y >= halfHeight && shot.y <= map::height - halfHeight;
    }

    void Spawn(PlayerId owner, const PlayerPose& pose) {
        if (!nextBulletId || bullets.size() >= max_bullets) return;
        constexpr float offset = player::gunOffset + player::gunLength + bullet::halfLength;
        const float dx = std::cos(pose.rotation);
        const float dy = std::sin(pose.rotation);
        const NetworkBullet shot{nextBulletId, owner, pose.x + dx * offset, pose.y + dy * offset, dx, dy};
        if (!InsideMap(shot)) return;
        bullets.push_back(shot);
        ++nextBulletId;
    }

    // sweep the entire rounded sprite through one step, only the first contact counts
    bool Advance(NetworkBullet& shot) {
        constexpr float step = bullet::speed / simulationHz;
        constexpr float reach = step + 2.0f * bullet::capOffset;
        constexpr float radius = player::radius + bullet::radius;
        const float startX = shot.x - shot.dx * bullet::capOffset;
        const float startY = shot.y - shot.dy * bullet::capOffset;
        ConnectedPlayer* nearest = nullptr;
        float closest = reach;
        for (auto& p : players) {
            if (!p.pose || p.id == shot.ownerId) continue;
            const float x = p.pose->x - startX;
            const float y = p.pose->y - startY;
            const float along = x * shot.dx + y * shot.dy;
            const float across = x * shot.dy - y * shot.dx;
            const float chordSquared = radius * radius - across * across;
            if (chordSquared < 0.0f) continue;
            const float halfChord = std::sqrt(chordSquared);
            if (along + halfChord < 0.0f) continue;
            const float entry = std::fmax(0.0f, along - halfChord);
            if (entry <= closest) {
                closest = entry;
                nearest = &p;
            }
        }
        if (nearest) {
            nearest->hitTicks = flashTicks;
            return true;
        }
        shot.x += shot.dx * step;
        shot.y += shot.dy * step;
        return !InsideMap(shot);
    }
};
}  // namespace server