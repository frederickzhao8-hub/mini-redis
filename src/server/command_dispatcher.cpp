#include "mini_redis/server/command_dispatcher.h"

#include <algorithm>
#include <chrono>
#include <cctype>
#include <sstream>
#include <stdexcept>

#include "mini_redis/protocol/resp_writer.h"

namespace mini_redis::server {

CommandDispatcher::CommandDispatcher(storage::KeyValueStore& store, const config::ServerConfig& config)
    : store_(store), config_(config) {}

std::string CommandDispatcher::dispatch(const protocol::RespValue& request) {
    try {
        if (request.type != protocol::RespType::Array) {
            return protocol::RespWriter::error("ERR protocol error: expected array");
        }

        std::vector<std::string> command;
        command.reserve(request.array_values.size());
        for (const auto& element : request.array_values) {
            switch (element.type) {
            case protocol::RespType::BulkString:
            case protocol::RespType::SimpleString:
                command.push_back(element.string_value);
                break;
            case protocol::RespType::Integer:
                command.push_back(std::to_string(element.integer_value));
                break;
            default:
                return protocol::RespWriter::error("ERR protocol error: command arguments must be strings");
            }
        }
        if (command.empty()) {
            return protocol::RespWriter::error("ERR empty command");
        }
        return handle_command(command);
    } catch (const std::exception& ex) {
        return protocol::RespWriter::error(std::string("ERR ") + ex.what());
    }
}

std::string CommandDispatcher::handle_command(const std::vector<std::string>& command) {
    const std::string operation = uppercase(command.front());
    if (operation == "PING") {
        return handle_ping(command);
    }
    if (operation == "ECHO") {
        return handle_echo(command);
    }
    if (operation == "SET") {
        return handle_set(command);
    }
    if (operation == "GET") {
        return handle_get(command);
    }
    if (operation == "DEL") {
        return handle_del(command);
    }
    if (operation == "EXISTS") {
        return handle_exists(command);
    }
    if (operation == "EXPIRE") {
        return handle_expire(command);
    }
    if (operation == "TTL") {
        return handle_ttl(command);
    }
    if (operation == "DBSIZE") {
        return handle_dbsize(command);
    }
    if (operation == "INFO") {
        return handle_info();
    }
    if (operation == "CONFIG") {
        return handle_config_get(command);
    }
    return protocol::RespWriter::error("ERR unknown command '" + command.front() + "'");
}

std::string CommandDispatcher::handle_ping(const std::vector<std::string>& command) const {
    if (command.size() == 1) {
        return protocol::RespWriter::simple_string("PONG");
    }
    if (command.size() == 2) {
        return protocol::RespWriter::bulk_string(command[1]);
    }
    return protocol::RespWriter::error("ERR wrong number of arguments for 'PING'");
}

std::string CommandDispatcher::handle_echo(const std::vector<std::string>& command) const {
    if (command.size() != 2) {
        return protocol::RespWriter::error("ERR wrong number of arguments for 'ECHO'");
    }
    return protocol::RespWriter::bulk_string(command[1]);
}

std::string CommandDispatcher::handle_set(const std::vector<std::string>& command) {
    if (command.size() < 3) {
        return protocol::RespWriter::error("ERR wrong number of arguments for 'SET'");
    }

    storage::SetOptions options;
    for (std::size_t index = 3; index < command.size(); ++index) {
        const std::string option = uppercase(command[index]);
        if (option == "EX" || option == "PX") {
            if (index + 1 >= command.size()) {
                return protocol::RespWriter::error("ERR syntax error");
            }
            std::int64_t ttl_value = 0;
            if (!try_parse_int64(command[index + 1], ttl_value) || ttl_value <= 0) {
                return protocol::RespWriter::error("ERR invalid expire time in 'SET'");
            }
            if (option == "EX") {
                options.ttl = std::chrono::milliseconds(ttl_value * 1000);
            } else {
                options.ttl = std::chrono::milliseconds(ttl_value);
            }
            ++index;
            continue;
        }
        if (option == "NX") {
            if (options.condition == storage::SetCondition::OnlyIfPresent) {
                return protocol::RespWriter::error("ERR syntax error");
            }
            options.condition = storage::SetCondition::OnlyIfAbsent;
            continue;
        }
        if (option == "XX") {
            if (options.condition == storage::SetCondition::OnlyIfAbsent) {
                return protocol::RespWriter::error("ERR syntax error");
            }
            options.condition = storage::SetCondition::OnlyIfPresent;
            continue;
        }
        return protocol::RespWriter::error("ERR syntax error");
    }

    const auto result = store_.set(command[1], command[2], options);
    if (result == storage::SetResult::ConditionNotMet) {
        return protocol::RespWriter::null_bulk_string();
    }
    return protocol::RespWriter::simple_string("OK");
}

std::string CommandDispatcher::handle_get(const std::vector<std::string>& command) {
    if (command.size() != 2) {
        return protocol::RespWriter::error("ERR wrong number of arguments for 'GET'");
    }
    const auto value = store_.get(command[1]);
    if (!value.has_value()) {
        return protocol::RespWriter::null_bulk_string();
    }
    return protocol::RespWriter::bulk_string(*value);
}

std::string CommandDispatcher::handle_del(const std::vector<std::string>& command) {
    if (command.size() < 2) {
        return protocol::RespWriter::error("ERR wrong number of arguments for 'DEL'");
    }
    std::vector<std::string> keys(command.begin() + 1, command.end());
    return protocol::RespWriter::integer(static_cast<std::int64_t>(store_.del_many(keys)));
}

std::string CommandDispatcher::handle_exists(const std::vector<std::string>& command) {
    if (command.size() < 2) {
        return protocol::RespWriter::error("ERR wrong number of arguments for 'EXISTS'");
    }
    std::vector<std::string> keys(command.begin() + 1, command.end());
    return protocol::RespWriter::integer(static_cast<std::int64_t>(store_.exists_many(keys)));
}

std::string CommandDispatcher::handle_expire(const std::vector<std::string>& command) {
    if (command.size() != 3) {
        return protocol::RespWriter::error("ERR wrong number of arguments for 'EXPIRE'");
    }
    std::int64_t ttl_seconds = 0;
    if (!try_parse_int64(command[2], ttl_seconds) || ttl_seconds <= 0) {
        return protocol::RespWriter::error("ERR value is not an integer or out of range");
    }
    const bool updated = store_.expire(command[1], std::chrono::milliseconds(ttl_seconds * 1000));
    return protocol::RespWriter::integer(updated ? 1 : 0);
}

std::string CommandDispatcher::handle_ttl(const std::vector<std::string>& command) {
    if (command.size() != 2) {
        return protocol::RespWriter::error("ERR wrong number of arguments for 'TTL'");
    }
    return protocol::RespWriter::integer(store_.ttl_seconds(command[1]));
}

std::string CommandDispatcher::handle_dbsize(const std::vector<std::string>& command) {
    if (command.size() != 1) {
        return protocol::RespWriter::error("ERR wrong number of arguments for 'DBSIZE'");
    }
    return protocol::RespWriter::integer(static_cast<std::int64_t>(store_.size()));
}

std::string CommandDispatcher::handle_info() const {
    const auto stats = store_.stats();
    std::ostringstream info;
    info << "# Server\n"
         << "port:" << config_.port << "\n"
         << "threads:" << config_.worker_threads << "\n"
         << "# Stats\n"
         << "keys:" << stats.key_count << "\n"
         << "hits:" << stats.hits << "\n"
         << "misses:" << stats.misses << "\n"
         << "evictions:" << stats.evictions << "\n"
         << "expired:" << stats.expired << "\n";
    return protocol::RespWriter::bulk_string(info.str());
}

std::string CommandDispatcher::handle_config_get(const std::vector<std::string>& command) const {
    if (command.size() != 3 || uppercase(command[1]) != "GET") {
        return protocol::RespWriter::error("ERR only CONFIG GET is supported");
    }

    const std::string key = command[2];
    std::string value;
    if (key == "*" || key == "port") {
        value = std::to_string(config_.port);
    } else if (key == "bind_address") {
        value = config_.bind_address;
    } else if (key == "worker_threads") {
        value = std::to_string(config_.worker_threads);
    } else if (key == "max_keys") {
        value = std::to_string(config_.max_keys);
    } else if (key == "expiration_check_interval_ms") {
        value = std::to_string(config_.expiration_check_interval_ms);
    } else if (key == "log_level") {
        value = std::to_string(static_cast<int>(config_.log_level));
    } else {
        return protocol::RespWriter::serialize(protocol::RespValue::make_array({}));
    }

    return protocol::RespWriter::serialize(protocol::RespValue::make_array({
        protocol::RespValue::make_bulk_string(key == "*" ? "port" : key),
        protocol::RespValue::make_bulk_string(value),
    }));
}

std::string CommandDispatcher::uppercase(std::string value) {
    std::transform(value.begin(), value.end(), value.begin(), [](unsigned char ch) {
        return static_cast<char>(std::toupper(ch));
    });
    return value;
}

bool CommandDispatcher::try_parse_int64(const std::string& value, std::int64_t& parsed) {
    try {
        std::size_t consumed = 0;
        const long long raw = std::stoll(value, &consumed);
        if (consumed != value.size()) {
            return false;
        }
        parsed = static_cast<std::int64_t>(raw);
        return true;
    } catch (const std::exception&) {
        return false;
    }
}

}  // namespace mini_redis::server
