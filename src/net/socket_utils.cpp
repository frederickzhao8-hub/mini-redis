#include "mini_redis/net/socket_utils.h"

#include <arpa/inet.h>
#include <cerrno>
#include <cstring>
#include <netinet/in.h>
#include <stdexcept>
#include <sys/socket.h>
#include <unistd.h>

namespace mini_redis::net {

int create_listen_socket(const std::string& bind_address, int port, int backlog) {
    const int fd = ::socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0) {
        throw std::runtime_error(describe_socket_error("socket"));
    }

    int reuse = 1;
    ::setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &reuse, sizeof(reuse));

    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_port = htons(static_cast<std::uint16_t>(port));
    if (::inet_pton(AF_INET, bind_address.c_str(), &address.sin_addr) != 1) {
        close_socket(fd);
        throw std::runtime_error("invalid bind address: " + bind_address);
    }

    if (::bind(fd, reinterpret_cast<const sockaddr*>(&address), sizeof(address)) < 0) {
        const std::string error = describe_socket_error("bind");
        close_socket(fd);
        throw std::runtime_error(error);
    }

    if (::listen(fd, backlog) < 0) {
        const std::string error = describe_socket_error("listen");
        close_socket(fd);
        throw std::runtime_error(error);
    }

    return fd;
}

int connect_socket(const std::string& host, int port) {
    const int fd = ::socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0) {
        throw std::runtime_error(describe_socket_error("socket"));
    }

    sockaddr_in address{};
    address.sin_family = AF_INET;
    address.sin_port = htons(static_cast<std::uint16_t>(port));
    if (::inet_pton(AF_INET, host.c_str(), &address.sin_addr) != 1) {
        close_socket(fd);
        throw std::runtime_error("invalid host address: " + host);
    }

    if (::connect(fd, reinterpret_cast<const sockaddr*>(&address), sizeof(address)) < 0) {
        const std::string error = describe_socket_error("connect");
        close_socket(fd);
        throw std::runtime_error(error);
    }

    return fd;
}

bool send_all(int fd, const std::string& payload) {
    return send_all(fd, payload.data(), payload.size());
}

bool send_all(int fd, const char* data, std::size_t length) {
    std::size_t sent = 0;
    while (sent < length) {
        const ssize_t written = ::send(fd, data + sent, length - sent, 0);
        if (written < 0) {
            if (errno == EINTR) {
                continue;
            }
            return false;
        }
        if (written == 0) {
            return false;
        }
        sent += static_cast<std::size_t>(written);
    }
    return true;
}

void close_socket(int fd) {
    if (fd >= 0) {
        ::close(fd);
    }
}

std::string describe_socket_error(const std::string& action) {
    return action + " failed: " + std::strerror(errno);
}

}  // namespace mini_redis::net
