#pragma once

#include <string>
#include <vector>

namespace mini_redis::net {

int create_listen_socket(const std::string& bind_address, int port, int backlog);
int connect_socket(const std::string& host, int port);
bool send_all(int fd, const std::string& payload);
bool send_all(int fd, const char* data, std::size_t length);
void close_socket(int fd);
std::string describe_socket_error(const std::string& action);

}  // namespace mini_redis::net
