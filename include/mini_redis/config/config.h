#pragma once

#include <cstddef>
#include <string>

namespace mini_redis::config {

enum class LogLevel {
    Trace,
    Debug,
    Info,
    Warn,
    Error
};

struct ServerConfig {
    std::string bind_address = "127.0.0.1";
    int port = 6379;
    std::size_t worker_threads = 4;
    std::size_t max_keys = 100000;
    int listen_backlog = 128;
    int socket_read_buffer = 8192;
    int expiration_check_interval_ms = 1000;
    std::string log_file;
    LogLevel log_level = LogLevel::Info;
};

class ConfigLoader {
public:
    static ServerConfig load_from_file(const std::string& path);
    static LogLevel parse_log_level(const std::string& value);
};

}  // namespace mini_redis::config
