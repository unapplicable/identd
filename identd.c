#include "identd.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <errno.h>
#include <sys/socket.h>
#include <sys/select.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <netdb.h>
#include <signal.h>
#include <time.h>

static volatile int running = 0;
static int master_socket = -1;
static IdentdConfig* g_config = NULL;

static void log_request(const char* client_ip, int client_port,
                        unsigned short server_port, unsigned short client_port_req,
                        const char* response) {
    time_t now = time(NULL);
    char timestamp[32];
    struct tm* tm_info = localtime(&now);
    strftime(timestamp, sizeof(timestamp), "%Y-%m-%d %H:%M:%S", tm_info);
    
    fprintf(stderr, "[%s] %s:%d -> request: %d,%d | response: %s\n",
            timestamp, client_ip, client_port, server_port, client_port_req, response);
}

int parse_ident_request(const char* request, int req_len,
                        unsigned short* server_port, unsigned short* client_port) {
    if (request == NULL || server_port == NULL || client_port == NULL) {
        return -1;
    }

    if (req_len < 3 || (size_t)req_len >= BUFFER_SIZE) {
        return -1;
    }

    char buf[BUFFER_SIZE];
    memcpy(buf, request, req_len);
    buf[req_len] = '\0';

    char* newline = strchr(buf, '\n');
    if (newline) *newline = '\0';
    char* cr = strchr(buf, '\r');
    if (cr) *cr = '\0';

    char* comma = strchr(buf, ',');
    if (comma == NULL) {
        return -1;
    }

    *comma = '\0';
    char* sport = buf;
    char* cport = comma + 1;

    char* endptr;
    long sp = strtol(sport, &endptr, 10);
    if (*endptr != '\0' || sp <= 0 || sp > 65535) {
        return -1;
    }
    *server_port = (unsigned short)sp;

    long cp = strtol(cport, &endptr, 10);
    if (*endptr != '\0' || cp <= 0 || cp > 65535) {
        return -1;
    }
    *client_port = (unsigned short)cp;

    return 0;
}

int build_ident_response(char* buffer, size_t buf_size,
                         unsigned short server_port, unsigned short client_port,
                         const char* username, size_t username_len) {
    if (buffer == NULL || username == NULL) {
        return -1;
    }

    if (username_len == 0) {
        username_len = strlen(username);
    }

    if (username_len >= buf_size - 50) {
        return -1;
    }

    int written = snprintf(buffer, buf_size, "%d,%d:USERID:UNIX:%.*s\r\n",
                           server_port, client_port, (int)username_len, username);
    
    if (written < 0 || (size_t)written >= buf_size) {
        return -1;
    }

    return written;
}

static int handle_client(int client_fd, struct sockaddr_in* client_addr) {
    char buffer[BUFFER_SIZE];
    char client_ip[INET_ADDRSTRLEN];
    
    inet_ntop(AF_INET, &(client_addr->sin_addr), client_ip, INET_ADDRSTRLEN);
    int client_port = ntohs(client_addr->sin_port);

    ssize_t bytes_read = recv(client_fd, buffer, BUFFER_SIZE - 1, 0);
    if (bytes_read <= 0) {
        return -1;
    }
    buffer[bytes_read] = '\0';

    unsigned short server_port, client_port_req;
    if (parse_ident_request(buffer, bytes_read, &server_port, &client_port_req) != 0) {
        const char* err_response = "INVALID\r\n";
        send(client_fd, err_response, strlen(err_response), 0);
        log_request(client_ip, client_port, 0, 0, "INVALID");
        return 0;
    }

    char response[BUFFER_SIZE];
    int resp_len = build_ident_response(response, sizeof(response),
                                         server_port, client_port_req,
                                         g_config->username, g_config->username_len);
    if (resp_len < 0) {
        const char* err_response = "ERROR:UNKNOWN\r\n";
        send(client_fd, err_response, strlen(err_response), 0);
        log_request(client_ip, client_port, server_port, client_port_req, "ERROR");
        return 0;
    }

    send(client_fd, response, resp_len, 0);
    log_request(client_ip, client_port, server_port, client_port_req, response);
    return 0;
}

static int create_bind_sockets(IdentdConfig* config) {
    for (int i = 0; i < config->ip_count; i++) {
        int sock = socket(AF_INET, SOCK_STREAM, 0);
        if (sock < 0) {
            perror("socket");
            return -1;
        }

        int opt = 1;
        setsockopt(sock, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

        struct sockaddr_in addr;
        memset(&addr, 0, sizeof(addr));
        addr.sin_family = AF_INET;
        addr.sin_port = htons(config->port);
        
        if (inet_pton(AF_INET, config->ips[i], &addr.sin_addr) <= 0) {
            fprintf(stderr, "Invalid IP address: %s\n", config->ips[i]);
            close(sock);
            return -1;
        }

        if (bind(sock, (struct sockaddr*)&addr, sizeof(addr)) < 0) {
            perror("bind");
            close(sock);
            return -1;
        }

        if (listen(sock, 10) < 0) {
            perror("listen");
            close(sock);
            return -1;
        }

        if (i == 0) {
            master_socket = sock;
        } else {
            close(sock);
        }
    }

    return master_socket;
}

int identd_start(const IdentdConfig* config) {
    if (config == NULL || config->username == NULL || config->ip_count == 0) {
        return -1;
    }

    g_config = (IdentdConfig*)config;
    if (g_config->username_len == 0) {
        g_config->username_len = strlen(g_config->username);
    }

    if (g_config->port == 0) {
        g_config->port = DEFAULT_PORT;
    }

    signal(SIGPIPE, SIG_IGN);
    signal(SIGINT, SIG_IGN);
    signal(SIGTERM, SIG_IGN);

    int sock = create_bind_sockets((IdentdConfig*)config);
    if (sock < 0) {
        return -1;
    }

    running = 1;
    fprintf(stderr, "Identd starting on port %d\n", config->port);
    for (int i = 0; i < config->ip_count; i++) {
        fprintf(stderr, "  Listening on %s\n", config->ips[i]);
    }
    fprintf(stderr, "  Username: %s\n", config->username);

    while (running) {
        fd_set readfds;
        FD_ZERO(&readfds);
        FD_SET(sock, &readfds);

        struct timeval tv = { .tv_sec = 1, .tv_usec = 0 };
        int ready = select(sock + 1, &readfds, NULL, NULL, &tv);
        
        if (ready < 0) {
            if (errno == EINTR) continue;
            break;
        }

        if (ready == 0) continue;

        struct sockaddr_in client_addr;
        socklen_t client_len = sizeof(client_addr);
        int client_fd = accept(sock, (struct sockaddr*)&client_addr, &client_len);
        
        if (client_fd < 0) {
            if (errno == EINTR || errno == EAGAIN) continue;
            perror("accept");
            continue;
        }

        handle_client(client_fd, &client_addr);
        close(client_fd);
    }

    close(sock);
    return 0;
}

void identd_stop(void) {
    running = 0;
}


