#ifndef IDENTD_H
#define IDENTD_H

#include <stddef.h>

#define MAX_IPS 16
#define MAX_USERNAME 64
#define BUFFER_SIZE 256
#define DEFAULT_PORT 113

typedef struct {
    char* username;
    size_t username_len;
    char* ips[MAX_IPS];
    int ip_count;
    int port;
} IdentdConfig;

int identd_start(const IdentdConfig* config);
void identd_stop(void);

int parse_ident_request(const char* request, int req_len,
                        unsigned short* server_port, unsigned short* client_port);
int build_ident_response(char* buffer, size_t buf_size,
                         unsigned short server_port, unsigned short client_port,
                         const char* username, size_t username_len);

#endif
