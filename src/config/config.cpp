#include "mini_redis/config/config.h"

#include <algorithm>
#include <cctype>
#include <fstream>
#include <stdexcept>
#include <unordered_map>

namespace mini_redis::config {

namespace {

std::string trim(const std::string& value) {
    std::size_t begin = 0;
    while (begin < value.size() && std::isspace(static_cast<unsigned char>(value[begin])) != 0) {
        ++begin;
    }

    std::size_t end = value.size();
    while (end > begin && std::isspace(static_cast<unsigned char>(value[end - 1])) != 0) {
        --end;
    }

    return value.substr(begin, end - begin);
}

std::string lowercase(std::string value) {
    std::transform(value.begin(), value.end(), value.begin(), [](unsigned char ch) {
        return static_cast<char>(std::tolower(ch));
    });
    return value;
}

std::size_t parse_size(const std::string& key, const std::string& value) {
    try {
        return static_cast<std::size_t>(std::stoull(value));
    } catch (const std::exception&) {
        throw std::runtime_error("invalid numeric value for config key: " + key);
    }
}

int parse_int(const std::string& key, const std::string& value) {
    try {
        return std::stoi(value);
    } catch (const std::exception&) {
        throw std::runtime_error("invalid integer value for config key: " + key);
    }
}

}  // namespace

ServerConfig ConfigLoader::load_from_file(const std::string& path) {
    std::ifstream input(path);
    if (!input.is_open()) {
        throw std::runtime_error("unable to open config file: " + path);
    }

    ServerConfig config;
    std::string line;
    std::size_t line_number = 0;

    while (std::getline(input, line)) {
        ++line_number;
        const std::string cleaned = trim(line);
        if (cleaned.empty() || cleaned[0] == '#' || cleaned[0] == ';') {
            continue;
        }

        const std::size_t separator = cleaned.find('=');
        if (separator == std::string::npos) {
            throw std::runtime_error("invalid config line " + std::to_string(line_number));
        }

        const std::string key = lowercase(trim(cleaned.substr(0, separator)));
        const std::string value = trim(cleaned.substr(separator + 1));

        if (key == "bind_address") {
            config.bind_address = value;
        } else if (key == "port") {
            config.port = parse_int(key, value);
        } else if (key == "worker_threads") {
            config.worker_threads = parse_size(key, value);
        } else if (key == "max_keys") {
            config.max_keys = parse_size(key, value);
        } else if (key == "listen_backlog") {
            config.listen_backlog = parse_int(key, value);
        } else if (key == "socket_read_buffer") {
            config.socket_read_buffer = parse_int(key, value);
        } else if (key == "expiration_check_interval_ms") {
            config.expiration_check_interval_ms = parse_int(key, value);
        } else if (key == "log_file") {
            config.log_file = value;
        } else if (key == "log_level") {
            config.log_level = parse_log_level(value);
        } else {
            throw std::runtime_error("unknown config key: " + key);
        }
    }

    if (config.worker_threads == 0) {
        throw std::runtime_error("worker_threads must be greater than zero");
    }
    if (config.max_keys == 0) {
        throw std::runtime_error("max_keys must be greater than zero");
    }
    if (config.port <= 0 || config.port > 65535) {
        throw std::runtime_error("port must be in range 1-65535");
    }

    return config;
}

LogLevel ConfigLoader::parse_log_level(const std::string& value) {
    const std::string normalized = lowercase(trim(value));
    if (normalized == "trace") {
        return LogLevel::Trace;
    }
    if (normalized == "debug") {
        return LogLevel::Debug;
    }
    if (normalized == "info") {
        return LogLevel::Info;
    }
    if (normalized == "warn" || normalized == "warning") {
        return LogLevel::Warn;
    }
    if (normalized == "error") {
        return LogLevel::Error;
    }
    throw std::runtime_error("unknown log level: " + value);
}

}  // namespace mini_redis::config
