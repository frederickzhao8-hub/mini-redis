#include <atomic>
#include <chrono>
#include <csignal>
#include <exception>
#include <iostream>
#include <thread>

#include "mini_redis/config/config.h"
#include "mini_redis/logging/logger.h"
#include "mini_redis/server/tcp_server.h"

namespace {

std::atomic<bool> g_keep_running{true};

void signal_handler(int) {
    g_keep_running.store(false);
}

}  // namespace

int main(int argc, char* argv[]) {
    try {
        mini_redis::config::ServerConfig config;
        if (argc > 1) {
            config = mini_redis::config::ConfigLoader::load_from_file(argv[1]);
        }

        mini_redis::logging::Logger::instance().configure(config.log_level, config.log_file);
        std::signal(SIGINT, signal_handler);
        std::signal(SIGTERM, signal_handler);

        mini_redis::server::TcpServer server(config);
        server.start();

        while (g_keep_running.load()) {
            std::this_thread::sleep_for(std::chrono::milliseconds(200));
        }

        server.stop();
        return 0;
    } catch (const std::exception& ex) {
        std::cerr << "mini_redis_server failed: " << ex.what() << '\n';
        return 1;
    }
}
