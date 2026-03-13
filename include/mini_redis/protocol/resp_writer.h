#pragma once

#include <string>

#include "mini_redis/protocol/resp_value.h"

namespace mini_redis::protocol {

class RespWriter {
public:
    static std::string serialize(const RespValue& value);
    static std::string simple_string(const std::string& value);
    static std::string error(const std::string& value);
    static std::string integer(std::int64_t value);
    static std::string bulk_string(const std::string& value);
    static std::string null_bulk_string();
};

}  // namespace mini_redis::protocol
