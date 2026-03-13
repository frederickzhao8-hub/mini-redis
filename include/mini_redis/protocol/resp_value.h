#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace mini_redis::protocol {

enum class RespType {
    SimpleString,
    Error,
    Integer,
    BulkString,
    Array,
    Null
};

struct RespValue {
    RespType type = RespType::Null;
    std::string string_value;
    std::int64_t integer_value = 0;
    std::vector<RespValue> array_values;

    static RespValue make_simple_string(std::string value);
    static RespValue make_error(std::string value);
    static RespValue make_integer(std::int64_t value);
    static RespValue make_bulk_string(std::string value);
    static RespValue make_array(std::vector<RespValue> values);
    static RespValue make_null();
};

}  // namespace mini_redis::protocol
