#include "mini_redis/logging/logger.h"

#include <chrono>
#include <ctime>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <thread>

namespace mini_redis::logging {

Logger& Logger::instance() {
    static Logger logger;
    return logger;
}

void Logger::configure(mini_redis::config::LogLevel level, const std::string& file_path) {
    std::lock_guard<std::mutex> lock(mutex_);
    threshold_ = level;
    file_stream_.close();
    file_stream_.clear();
    if (!file_path.empty()) {
        file_stream_.open(file_path, std::ios::app);
        if (!file_stream_.is_open()) {
            throw std::runtime_error("failed to open log file: " + file_path);
        }
    }
}

void Logger::log(mini_redis::config::LogLevel level, const std::string& message) {
    if (static_cast<int>(level) < static_cast<int>(threshold_)) {
        return;
    }

    const std::string line = format_line(level, message);

    std::lock_guard<std::mutex> lock(mutex_);
    std::clog << line << '\n';
    if (file_stream_.is_open()) {
        file_stream_ << line << '\n';
        file_stream_.flush();
    }
}

void Logger::trace(const std::string& message) {
    log(mini_redis::config::LogLevel::Trace, message);
}

void Logger::debug(const std::string& message) {
    log(mini_redis::config::LogLevel::Debug, message);
}

void Logger::info(const std::string& message) {
    log(mini_redis::config::LogLevel::Info, message);
}

void Logger::warn(const std::string& message) {
    log(mini_redis::config::LogLevel::Warn, message);
}

void Logger::error(const std::string& message) {
    log(mini_redis::config::LogLevel::Error, message);
}

std::string Logger::format_line(mini_redis::config::LogLevel level, const std::string& message) const {
    const auto now = std::chrono::system_clock::now();
    const std::time_t now_time = std::chrono::system_clock::to_time_t(now);

    std::tm time_info{};
#if defined(_WIN32)
    localtime_s(&time_info, &now_time);
#else
    localtime_r(&now_time, &time_info);
#endif

    std::ostringstream output;
    output << std::put_time(&time_info, "%Y-%m-%d %H:%M:%S")
           << " [" << level_name(level) << "]"
           << " [tid=" << std::this_thread::get_id() << "] "
           << message;
    return output.str();
}

std::string Logger::level_name(mini_redis::config::LogLevel level) {
    switch (level) {
    case mini_redis::config::LogLevel::Trace:
        return "TRACE";
    case mini_redis::config::LogLevel::Debug:
        return "DEBUG";
    case mini_redis::config::LogLevel::Info:
        return "INFO";
    case mini_redis::config::LogLevel::Warn:
        return "WARN";
    case mini_redis::config::LogLevel::Error:
        return "ERROR";
    }
    return "UNKNOWN";
}

}  // namespace mini_redis::logging
