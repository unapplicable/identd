#include "identd.hpp"
#include <iostream>
#include <cstdlib>
#include <csignal>

namespace {
identd::Identd* g_identd = nullptr;
}

int main(int argc, char* argv[]) {
    if (argc < 3) {
        std::cerr << "Usage: " << argv[0] << " <username> <ip1> [ip2] ..." << std::endl;
        return 1;
    }

    identd::Config config;
    config.username = argv[1];

    for (int i = 2; i < argc; i++) {
        if (argv[i] && argv[i][0] != '\0') {
            config.ips.push_back(argv[i]);
        }
    }

    if (config.ips.empty()) {
        std::cerr << "At least one IP address required" << std::endl;
        return 1;
    }

    signal(SIGINT, [](int) { if (g_identd) g_identd->stop(); });
    signal(SIGTERM, [](int) { if (g_identd) g_identd->stop(); });

    try {
        g_identd = new identd::Identd(config);
        g_identd->start();
        delete g_identd;
    } catch (const std::exception& e) {
        std::cerr << "Error: " << e.what() << std::endl;
        return 1;
    }

    return 0;
}
