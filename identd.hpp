#pragma once

#include <cstdint>
#include <string>
#include <vector>
#include <array>
#include <atomic>
#include <sys/socket.h>
#include <netinet/in.h>

namespace identd {

constexpr size_t MAX_IPS = 16;
constexpr size_t MAX_USERNAME = 64;
constexpr size_t BUFFER_SIZE = 256;
constexpr uint16_t DEFAULT_PORT = 113;

struct Config {
    std::string username;
    std::vector<std::string> ips;
    uint16_t port = DEFAULT_PORT;
};

struct IdentRequest {
    uint16_t server_port;
    uint16_t client_port;
};

IdentRequest parseRequest(const std::string& request);
std::string buildResponse(const IdentRequest& req, const std::string& username);

class Identd {
public:
    explicit Identd(const Config& config);
    ~Identd();

    void start();
    void stop();

private:
    Config config_;
    int server_socket_;
    std::vector<int> master_sockets_;
    std::atomic<bool> running_;

    int createAndBind();
    void handleClient(int client_fd, const sockaddr_in& client_addr);
    void logRequest(const std::string& client_ip, int client_port,
                   const IdentRequest& req, const std::string& response);
    void logError(const std::string& client_ip, int client_port,
                  const std::string& request, const char* error);
};

std::string trim(const std::string& s);
std::pair<uint16_t, uint16_t> parsePortNumbers(const std::string& s);

}
