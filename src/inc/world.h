#pragma once

#include <cstdint>

// shared by movement code and position checks of receiver
namespace map {
inline constexpr int width = 1200;
inline constexpr int height = 640;
}  // namespace map

namespace player {
inline constexpr float radius = 25.0f;
inline constexpr float gunOffset = 15.0f;
inline constexpr float gunLength = 20.0f;
}  // namespace player

namespace bullet {
inline constexpr float radius = 4.0f;
inline constexpr float halfLength = 12.0f;
inline constexpr float capOffset = halfLength - radius;
inline constexpr float speed = 700.0f;
inline constexpr std::uint32_t cooldownMs = 150;
}  // namespace bullet