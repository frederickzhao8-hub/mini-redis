#pragma once

#include <string>
#include <vector>

#include "mini_redis/config/config.h"
#include "mini_redis/protocol/resp_value.h"
#include "mini_redis/storage/key_value_store.h"

namespace mini_redis::server {

class CommandDispatcher {
public:
    CommandDispatcher(storage::KeyValueStore& store, const config::ServerConfig& config);

    std::string dispatch(const protocol::RespValue& request);

private:
    std::string handle_command(const std::vector<std::string>& command);
    std::string handle_ping(const std::vector<std::string>& command) const;
    std::string handle_echo(const std::vector<std::string>& command) const;
    std::string handle_set(const std::vector<std::string>& command);
    std::string handle_get(const std::vector<std::string>& command);
    std::string handle_del(const std::vector<std::string>& command);
    std::string handle_exists(const std::vector<std::string>& command);
    std::string handle_expire(const std::vector<std::string>& command);
    std::string handle_ttl(const std::vector<std::string>& command);
    std::string handle_dbsize(const std::vector<std::string>& command);
    std::string handle_info() const;
    std::string handle_config_get(const std::vector<std::string>& command) const;

    static std::string uppercase(std::string value);
    static bool try_parse_int64(const std::string& value, std::int64_t& parsed);

    storage::KeyValueStore& store_;
    const config::ServerConfig& config_;
};

}  // namespace mini_redis::server
