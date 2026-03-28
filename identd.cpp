#include "identd.hpp"
#include <iostream>
#include <cstring>
#include <unistd.h>
#include <errno.h>
#include <sys/socket.h>
#include <sys/select.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <signal.h>
#include <ctime>
#include <sstream>
#include <iomanip>

namespace identd {

namespace {

std::string currentTimestamp() {
    std::time_t now = std::time(nullptr);
    std::tm* tm_info = std::localtime(&now);
    std::ostringstream oss;
    oss << std::put_time(tm_info, "%Y-%m-%d %H:%M:%S");
    return oss.str();
}

}

IdentRequest parseRequest(const std::string& request) {
    IdentRequest req{};
    
    auto trimmed = trim(request);
    if (trimmed.empty()) {
        throw std::invalid_argument("empty request");
    }

    auto ports = parsePortNumbers(trimmed);
    req.server_port = ports.first;
    req.client_port = ports.second;

    return req;
}

std::string buildResponse(const IdentRequest& req, const std::string& username) {
    std::ostringstream oss;
    oss << req.server_port << "," << req.client_port 
        << ":USERID:UNIX:" << username << "\r\n";
    return oss.str();
}

Identd::Identd(const Config& config) 
    : config_(config)
    , server_socket_(-1)
    , running_(false) {
    if (config_.username.empty()) {
        throw std::invalid_argument("username cannot be empty");
    }
    if (config_.ips.empty()) {
        throw std::invalid_argument("at least one IP address required");
    }
    if (config_.port == 0) {
        config_.port = DEFAULT_PORT;
    }
}

Identd::~Identd() {
    stop();
}

int Identd::createAndBind() {
    std::vector<int> sockets;
    
    for (const auto& ip : config_.ips) {
        if (ip.empty()) {
            continue;
        }
        int sock = socket(AF_INET, SOCK_STREAM, 0);
        if (sock < 0) {
            std::cerr << "socket: " << strerror(errno) << std::endl;
            for (int s : sockets) close(s);
            return -1;
        }

        int opt = 1;
        setsockopt(sock, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

        struct sockaddr_in addr{};
        addr.sin_family = AF_INET;
        addr.sin_port = htons(config_.port);
        
        if (ip == "0.0.0.0") {
            addr.sin_addr.s_addr = INADDR_ANY;
        } else if (inet_pton(AF_INET, ip.c_str(), &addr.sin_addr) <= 0) {
            std::cerr << "Invalid IP address: " << ip << std::endl;
            close(sock);
            for (int s : sockets) close(s);
            return -1;
        }

        if (bind(sock, (struct sockaddr*)&addr, sizeof(addr)) < 0) {
            std::cerr << "bind to " << ip << ": " << strerror(errno) << std::endl;
            close(sock);
            for (int s : sockets) close(s);
            return -1;
        }

        if (listen(sock, 10) < 0) {
            std::cerr << "listen: " << strerror(errno) << std::endl;
            close(sock);
            for (int s : sockets) close(s);
            return -1;
        }
        
        sockets.push_back(sock);
    }

    if (sockets.empty()) return -1;
    
    if (sockets.size() == 1) {
        server_socket_ = sockets[0];
        return sockets[0];
    }

    master_sockets_ = std::move(sockets);
    server_socket_ = master_sockets_[0];
    return server_socket_;
}

void Identd::logRequest(const std::string& client_ip, int client_port,
                       const IdentRequest& req, const std::string& response) {
    std::cerr << "[" << currentTimestamp() << "] " 
              << client_ip << ":" << client_port << " -> "
              << "request: " << req.server_port << "," << req.client_port << " | "
              << "response: " << response << std::endl;
}

void Identd::logError(const std::string& client_ip, int client_port,
                      const std::string& request, const char* error) {
    std::cerr << "[" << currentTimestamp() << "] " 
              << client_ip << ":" << client_port << " -> "
              << "ERROR: " << error << " | packet: ";
    for (size_t i = 0; i < request.size() && i < 64; ++i) {
        unsigned char c = static_cast<unsigned char>(request[i]);
        if (c >= 32 && c < 127) {
            std::cerr << c;
        } else {
            std::cerr << "\\x" << std::hex << std::setfill('0') << std::setw(2) << (int)c << std::dec;
        }
    }
    std::cerr << std::endl;
}

void Identd::handleClient(int client_fd, const sockaddr_in& client_addr) {
    char buffer[BUFFER_SIZE];
    
    char client_ip[INET_ADDRSTRLEN];
    inet_ntop(AF_INET, &client_addr.sin_addr, client_ip, INET_ADDRSTRLEN);
    int client_port = ntohs(client_addr.sin_port);

    ssize_t bytes_read = recv(client_fd, buffer, BUFFER_SIZE - 1, 0);
    if (bytes_read <= 0) {
        return;
    }
    buffer[bytes_read] = '\0';

    std::string request(buffer, bytes_read);
    
    IdentRequest req{};
    std::string response;
    
    try {
        req = parseRequest(request);
        response = buildResponse(req, config_.username);
    } catch (const std::exception& e) {
        response = "INVALID\r\n";
        logError(client_ip, client_port, request, e.what());
    }

    send(client_fd, response.c_str(), response.length(), 0);
    logRequest(client_ip, client_port, req, response);
}

void Identd::start() {
    signal(SIGPIPE, SIG_IGN);

    server_socket_ = createAndBind();
    if (server_socket_ < 0) {
        throw std::runtime_error("failed to create/bind socket");
    }

    running_ = true;
    
    std::cerr << "Identd starting on port " << config_.port << std::endl;
    for (const auto& ip : config_.ips) {
        std::cerr << "  Listening on " << ip << std::endl;
    }
    std::cerr << "  Username: " << config_.username << std::endl;

    std::vector<int> sockets;
    if (master_sockets_.empty()) {
        sockets.push_back(server_socket_);
    } else {
        sockets = master_sockets_;
    }

    while (running_) {
        fd_set readfds;
        FD_ZERO(&readfds);
        
        int max_fd = -1;
        for (int sock : sockets) {
            FD_SET(sock, &readfds);
            if (sock > max_fd) max_fd = sock;
        }

        struct timeval tv = { .tv_sec = 1, .tv_usec = 0 };
        int ready = select(max_fd + 1, &readfds, nullptr, nullptr, &tv);
        
        if (!running_) break;
        
        if (ready < 0) {
            if (errno == EINTR) continue;
            break;
        }

        if (ready == 0) continue;

        for (int sock : sockets) {
            if (FD_ISSET(sock, &readfds)) {
                struct sockaddr_in client_addr;
                socklen_t client_len = sizeof(client_addr);
                int client_fd = accept(sock, (struct sockaddr*)&client_addr, &client_len);
                
                if (client_fd >= 0) {
                    handleClient(client_fd, client_addr);
                    close(client_fd);
                }
            }
        }
    }

    for (int sock : master_sockets_) {
        close(sock);
    }
    master_sockets_.clear();
    
    if (server_socket_ >= 0) {
        close(server_socket_);
        server_socket_ = -1;
    }
}

void Identd::stop() {
    running_ = false;
    for (int sock : master_sockets_) {
        close(sock);
    }
    master_sockets_.clear();
    
    if (server_socket_ >= 0) {
        close(server_socket_);
        server_socket_ = -1;
    }
}

std::string trim(const std::string& s) {
    auto isSpace = [](unsigned char c) {
        return c == ' ' || c == '\t' || c == '\r' || c == '\n';
    };
    
    size_t start = 0;
    while (start < s.length() && isSpace(s[start])) {
        start++;
    }
    size_t end = s.length();
    while (end > start && isSpace(s[end-1])) {
        end--;
    }
    return s.substr(start, end - start);
}

std::pair<uint16_t, uint16_t> parsePortNumbers(const std::string& s) {
    size_t comma_pos = s.find(',');
    if (comma_pos == std::string::npos) {
        throw std::invalid_argument("no comma separator");
    }

    std::string sport = s.substr(0, comma_pos);
    std::string cport = s.substr(comma_pos + 1);

    sport = trim(sport);
    cport = trim(cport);

    size_t pos;
    long sp = std::stol(sport, &pos);
    if (pos != sport.length() || sp <= 0 || sp > 65535) {
        throw std::invalid_argument("invalid server port");
    }

    long cp = std::stol(cport, &pos);
    if (pos != cport.length() || cp <= 0 || cp > 65535) {
        throw std::invalid_argument("invalid client port");
    }

    return {static_cast<uint16_t>(sp), static_cast<uint16_t>(cp)};
}

}
