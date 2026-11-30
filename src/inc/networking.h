#pragma once

// separate enet.h from raylib.h due to name collisions on Windows

bool InitializeENet();

// NETWORKING CONSTANTS

namespace server {

}

namespace client {

}

namespace errorMessages {
inline constexpr const char* enetInitializationFailed = "Failed to initialize ENet.";
}