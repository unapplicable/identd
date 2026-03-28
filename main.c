#include "identd.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <signal.h>

extern void identd_stop(void);

int main(int argc, char* argv[]) {
    if (argc < 3) {
        fprintf(stderr, "Usage: %s <username> <ip1> [ip2] ...\n", argv[0]);
        return 1;
    }

    IdentdConfig config = {0};
    config.username = argv[1];
    config.username_len = strlen(config.username);
    config.port = DEFAULT_PORT;

    for (int i = 2; i < argc && config.ip_count < MAX_IPS; i++) {
        config.ips[config.ip_count++] = argv[i];
    }

    if (config.ip_count == 0) {
        fprintf(stderr, "At least one IP address required\n");
        return 1;
    }

    signal(SIGINT, SIG_IGN);
    signal(SIGTERM, SIG_IGN);

    identd_start(&config);
    return 0;
}
