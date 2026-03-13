#include "mini_redis/server/tcp_server.h"

#include <cerrno>
#include <chrono>
#include <cstring>
#include <stdexcept>
#include <string>
#include <vector>

#include <sys/socket.h>
#include <netinet/in.h>
#include <unistd.h>

#include "mini_redis/logging/logger.h"
#include "mini_redis/net/socket_utils.h"
#include "mini_redis/protocol/resp_parser.h"
#include "mini_redis/protocol/resp_writer.h"

namespace mini_redis::server {

TcpServer::TcpServer(const config::ServerConfig& config)
    : config_(config),
      store_(config.max_keys),
      dispatcher_(store_, config_),
      thread_pool_(config.worker_threads) {}

TcpServer::~TcpServer() {
    stop();
}

void TcpServer::start() {
    if (running_.exchange(true)) {
        return;
    }

    listen_fd_ = net::create_listen_socket(config_.bind_address, config_.port, config_.listen_backlog);
    logging::Logger::instance().info(
        "listening on " + config_.bind_address + ":" + std::to_string(config_.port));

    accept_thread_ = std::thread([this]() { accept_loop(); });
    expiration_thread_ = std::thread([this]() { expiration_loop(); });
}

void TcpServer::stop() {
    if (!running_.exchange(false)) {
        return;
    }

    if (listen_fd_ >= 0) {
        ::shutdown(listen_fd_, SHUT_RDWR);
        net::close_socket(listen_fd_);
        listen_fd_ = -1;
    }

    {
        std::lock_guard<std::mutex> lock(client_mutex_);
        for (const int client_fd : client_fds_) {
            ::shutdown(client_fd, SHUT_RDWR);
            net::close_socket(client_fd);
        }
        client_fds_.clear();
    }

    if (accept_thread_.joinable()) {
        accept_thread_.join();
    }
    if (expiration_thread_.joinable()) {
        expiration_thread_.join();
    }
    thread_pool_.shutdown();
}

bool TcpServer::running() const noexcept {
    return running_.load();
}

void TcpServer::accept_loop() {
    while (running()) {
        sockaddr_in client_address{};
        socklen_t address_length = sizeof(client_address);
        const int client_fd =
            ::accept(listen_fd_, reinterpret_cast<sockaddr*>(&client_address), &address_length);
        if (client_fd < 0) {
            if (!running()) {
                break;
            }
            if (errno == EINTR) {
                continue;
            }
            logging::Logger::instance().warn(net::describe_socket_error("accept"));
            continue;
        }

        register_client(client_fd);
        try {
            thread_pool_.submit([this, client_fd]() { session_loop(client_fd); });
        } catch (const std::exception& ex) {
            logging::Logger::instance().error(ex.what());
            unregister_client(client_fd);
            net::close_socket(client_fd);
        }
    }
}

void TcpServer::session_loop(int client_fd) {
    protocol::RespParser parser;
    std::vector<char> read_buffer(static_cast<std::size_t>(config_.socket_read_buffer));

    while (running()) {
        const ssize_t bytes_read = ::recv(client_fd, read_buffer.data(), read_buffer.size(), 0);
        if (bytes_read == 0) {
            break;
        }
        if (bytes_read < 0) {
            if (errno == EINTR) {
                continue;
            }
            if (running()) {
                logging::Logger::instance().warn(net::describe_socket_error("recv"));
            }
            break;
        }

        parser.append(std::string_view(read_buffer.data(), static_cast<std::size_t>(bytes_read)));
        while (true) {
            try {
                auto frame = parser.next();
                if (!frame.has_value()) {
                    break;
                }
                const std::string response = dispatcher_.dispatch(*frame);
                if (!net::send_all(client_fd, response)) {
                    break;
                }
            } catch (const std::exception& ex) {
                const std::string response = protocol::RespWriter::error(std::string("ERR ") + ex.what());
                net::send_all(client_fd, response);
                break;
            }
        }
    }

    unregister_client(client_fd);
    net::close_socket(client_fd);
}

void TcpServer::expiration_loop() {
    const auto sleep_duration = std::chrono::milliseconds(config_.expiration_check_interval_ms);
    while (running()) {
        const std::size_t removed = store_.purge_expired();
        if (removed > 0) {
            logging::Logger::instance().debug("expired " + std::to_string(removed) + " keys");
        }
        std::this_thread::sleep_for(sleep_duration);
    }
}

void TcpServer::register_client(int client_fd) {
    std::lock_guard<std::mutex> lock(client_mutex_);
    client_fds_.insert(client_fd);
}

void TcpServer::unregister_client(int client_fd) {
    std::lock_guard<std::mutex> lock(client_mutex_);
    client_fds_.erase(client_fd);
}

}  // namespace mini_redis::server
