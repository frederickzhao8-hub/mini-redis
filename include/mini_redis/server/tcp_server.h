#pragma once

#include <atomic>
#include <mutex>
#include <thread>
#include <unordered_set>

#include "mini_redis/concurrency/thread_pool.h"
#include "mini_redis/config/config.h"
#include "mini_redis/server/command_dispatcher.h"
#include "mini_redis/storage/key_value_store.h"

namespace mini_redis::server {

class TcpServer {
public:
    explicit TcpServer(const config::ServerConfig& config);
    ~TcpServer();

    TcpServer(const TcpServer&) = delete;
    TcpServer& operator=(const TcpServer&) = delete;

    void start();
    void stop();
    bool running() const noexcept;

private:
    void accept_loop();
    void session_loop(int client_fd);
    void expiration_loop();
    void register_client(int client_fd);
    void unregister_client(int client_fd);

    config::ServerConfig config_;
    storage::KeyValueStore store_;
    CommandDispatcher dispatcher_;
    concurrency::ThreadPool thread_pool_;
    std::atomic<bool> running_{false};
    int listen_fd_ = -1;
    std::thread accept_thread_;
    std::thread expiration_thread_;
    std::mutex client_mutex_;
    std::unordered_set<int> client_fds_;
};

}  // namespace mini_redis::server
