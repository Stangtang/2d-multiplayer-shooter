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