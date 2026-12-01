#include <cstdlib>
#include <iostream>

#include "inc/enet.h"
#include "inc/networking.h"

int main() {
    if (!InitializeENet()) {
        std::cerr << logMessages::enetInitializationFailed << '\n';
        std::exit(EXIT_FAILURE);
    }

    ENetHost* server = CreateServerHost();
    if (!server) {
        std::cerr << logMessages::serverHostCreationFailed << '\n';
        std::exit(EXIT_FAILURE);
    }

    ENetEvent event;
    while (true) {
        if (enet_host_service(server, &event, server::event_idle_timeout_ms) <= 0) {
            continue;
        }

        switch (event.type) {
        }
    }

    std::exit(EXIT_SUCCESS);
}
