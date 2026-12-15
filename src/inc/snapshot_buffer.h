#pragma once

#include <algorithm>
#include <cmath>
#include <deque>
#include <numbers>
#include <utility>

#include "networking.h"

// play remote movement two server ticks behind the stream (100 ms at 20 Hz)
// measure time relative to the newest tick so clients need no synchronized clock
class SnapshotBuffer {
   public:
    void Advance(float dt) {
        silentSeconds += dt;
        if (silentSeconds >= 1.0f) frames.clear();  // hide stale objects while waiting for recovery
        ticksBehind = (std::max)(0.0f, ticksBehind - dt * 1000.0f / positionIntervalMs);
        Trim();
    }

    bool TimedOut() const { return silentSeconds >= connectionTimeoutMs / 1000.0f; }

    void Push(PlayerSnapshot snapshot) {
        if (!frames.empty()) {
            // unsigned subtraction handles a 32-bit tick wrapping to zero
            const std::uint32_t gap = snapshot.tick - frames.back().tick;
            if (gap == 0 || gap >= 0x80000000u) return;
            if (gap > maxGapTicks) {
                frames.clear();  // resume at the new position after a long interruption
            } else {
                ticksBehind = (std::min)(ticksBehind + gap, delayTicks + 1.0f);
            }
        }
        if (frames.empty()) ticksBehind = delayTicks;
        silentSeconds = 0.0f;
        frames.push_back(std::move(snapshot));
        Trim();
    }

    const PlayerSnapshot& Latest() const {
        static const PlayerSnapshot empty;
        return frames.empty() ? empty : frames.back();
    }

    // show impacts and bullet removal on the same timeline as remote movement
    const PlayerSnapshot& Playback() const {
        return frames.empty() ? Latest() : frames.front();
    }

    bool WasHit(PlayerId id) const {
        const auto& players = Playback().players;
        const auto it = std::ranges::find(players, id, &NetworkPlayer::id);
        return it != players.end() && it->hit;
    }

    NetworkBullet Sample(const NetworkBullet& shot) const {
        if (frames.size() < 2) return shot;
        const auto& next = frames[1];
        const auto it = std::ranges::lower_bound(next.bullets, shot.id, {}, &NetworkBullet::id);
        if (it == next.bullets.end() || it->id != shot.id) return shot;
        const float age = static_cast<float>(frames.back().tick - frames.front().tick);
        const float span = static_cast<float>(next.tick - frames.front().tick);
        const float t = std::clamp((age - ticksBehind) / span, 0.0f, 1.0f);
        return {shot.id, shot.ownerId, std::lerp(shot.x, it->x, t), std::lerp(shot.y, it->y, t),
                shot.dx, shot.dy};
    }

    // the newest roster controls visibility
    // match by ID even if the server reuses a slot
    PlayerPose Sample(const NetworkPlayer& player) const {
        const PlayerPose* before = nullptr;
        float beforeAge = 0.0f;
        for (const auto& frame : frames) {
            const auto it = std::ranges::find(frame.players, player.id, &NetworkPlayer::id);
            if (it == frame.players.end()) continue;

            const float age = static_cast<float>(frames.back().tick - frame.tick);
            if (age >= ticksBehind) {
                before = &it->pose;
                beforeAge = age;
                continue;
            }
            if (!before) return it->pose;  // hold a new player's first known pose

            const float t = (beforeAge - ticksBehind) / (beforeAge - age);
            constexpr float fullTurn = 2.0f * std::numbers::pi_v<float>;
            const float turn = std::remainder(it->pose.rotation - before->rotation, fullTurn);
            return {std::lerp(before->x, it->pose.x, t),
                    std::lerp(before->y, it->pose.y, t),
                    before->rotation + turn * t};
        }
        return player.pose;  // hold the latest pose when the stream stalls
    }

   private:
    static constexpr float delayTicks = 2.0f;
    static constexpr std::uint32_t maxGapTicks = 4;
    std::deque<PlayerSnapshot> frames;
    float ticksBehind = delayTicks;
    float silentSeconds = 0.0f;

    void Trim() {
        // retain just one sample at or before the playback time
        while (frames.size() > 1 && frames.back().tick - frames[1].tick >= ticksBehind) {
            frames.pop_front();
        }
    }
};