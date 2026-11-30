// separate enet.h from raylib.h due to name collisions on Windows

#pragma once

bool InitializeENet();

// NETWORKING CONSTANTS

namespace server {

}

namespace client {

}

namespace errorMessages {
inline constexpr const char* enetInitializationFailed = "An error occurred while initializing ENet.";
}