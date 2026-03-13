#pragma once

#include <fstream>
#include <mutex>
#include <string>

#include "mini_redis/config/config.h"

namespace mini_redis::logging {

class Logger {
public:
    static Logger& instance();

    void configure(mini_redis::config::LogLevel level, const std::string& file_path);
    void log(mini_redis::config::LogLevel level, const std::string& message);

    void trace(const std::string& message);
    void debug(const std::string& message);
    void info(const std::string& message);
    void warn(const std::string& message);
    void error(const std::string& message);

private:
    Logger() = default;

    std::string format_line(mini_redis::config::LogLevel level, const std::string& message) const;
    static std::string level_name(mini_redis::config::LogLevel level);

    mini_redis::config::LogLevel threshold_ = mini_redis::config::LogLevel::Info;
    std::mutex mutex_;
    std::ofstream file_stream_;
};

}  // namespace mini_redis::logging
