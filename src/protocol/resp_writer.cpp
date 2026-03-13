#include "mini_redis/protocol/resp_writer.h"

#include <sstream>

namespace mini_redis::protocol {

std::string RespWriter::serialize(const RespValue& value) {
    switch (value.type) {
    case RespType::SimpleString:
        return simple_string(value.string_value);
    case RespType::Error:
        return error(value.string_value);
    case RespType::Integer:
        return integer(value.integer_value);
    case RespType::BulkString:
        return bulk_string(value.string_value);
    case RespType::Null:
        return null_bulk_string();
    case RespType::Array: {
        std::ostringstream output;
        output << "*" << value.array_values.size() << "\r\n";
        for (const auto& item : value.array_values) {
            output << serialize(item);
        }
        return output.str();
    }
    }
    return error("ERR unsupported RESP type");
}

std::string RespWriter::simple_string(const std::string& value) {
    return "+" + value + "\r\n";
}

std::string RespWriter::error(const std::string& value) {
    return "-" + value + "\r\n";
}

std::string RespWriter::integer(std::int64_t value) {
    return ":" + std::to_string(value) + "\r\n";
}

std::string RespWriter::bulk_string(const std::string& value) {
    return "$" + std::to_string(value.size()) + "\r\n" + value + "\r\n";
}

std::string RespWriter::null_bulk_string() {
    return "$-1\r\n";
}

}  // namespace mini_redis::protocol
