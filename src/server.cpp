#include <iostream>

#include "inc/networking.h"

int main() {
    if (!InitializeENet()) {
        std::cerr << errorMessages::enetInitializationFailed << '\n';
    }
}