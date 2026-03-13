#include "mini_redis/protocol/resp_parser.h"

#include <cstdlib>
#include <stdexcept>

namespace mini_redis::protocol {

namespace {

std::int64_t parse_integer_token(const std::string& token) {
    std::size_t consumed = 0;
    const long long value = std::stoll(token, &consumed);
    if (consumed != token.size()) {
        throw std::runtime_error("invalid RESP integer token");
    }
    return static_cast<std::int64_t>(value);
}

}  // namespace

RespValue RespValue::make_simple_string(std::string value) {
    RespValue resp;
    resp.type = RespType::SimpleString;
    resp.string_value = std::move(value);
    return resp;
}

RespValue RespValue::make_error(std::string value) {
    RespValue resp;
    resp.type = RespType::Error;
    resp.string_value = std::move(value);
    return resp;
}

RespValue RespValue::make_integer(std::int64_t value) {
    RespValue resp;
    resp.type = RespType::Integer;
    resp.integer_value = value;
    return resp;
}

RespValue RespValue::make_bulk_string(std::string value) {
    RespValue resp;
    resp.type = RespType::BulkString;
    resp.string_value = std::move(value);
    return resp;
}

RespValue RespValue::make_array(std::vector<RespValue> values) {
    RespValue resp;
    resp.type = RespType::Array;
    resp.array_values = std::move(values);
    return resp;
}

RespValue RespValue::make_null() {
    RespValue resp;
    resp.type = RespType::Null;
    return resp;
}

void RespParser::append(std::string_view chunk) {
    buffer_.append(chunk.data(), chunk.size());
}

std::size_t RespParser::buffered_bytes() const noexcept {
    return buffer_.size();
}

std::optional<RespValue> RespParser::next() {
    const auto parsed = parse_value(0);
    if (!parsed.has_value()) {
        return std::nullopt;
    }

    RespValue value = parsed->value;
    buffer_.erase(0, parsed->consumed);
    return value;
}

std::optional<RespParser::ParseResult> RespParser::parse_value(std::size_t start) const {
    if (start >= buffer_.size()) {
        return std::nullopt;
    }

    const char prefix = buffer_[start];
    if (prefix == '+' || prefix == '-' || prefix == ':') {
        const auto line_end = find_crlf(start + 1);
        if (!line_end.has_value()) {
            return std::nullopt;
        }
        const std::string token = buffer_.substr(start + 1, *line_end - (start + 1));
        ParseResult result;
        if (prefix == '+') {
            result.value = RespValue::make_simple_string(token);
        } else if (prefix == '-') {
            result.value = RespValue::make_error(token);
        } else {
            result.value = RespValue::make_integer(parse_integer_token(token));
        }
        result.consumed = *line_end + 2 - start;
        return result;
    }

    if (prefix == '$') {
        const auto line_end = find_crlf(start + 1);
        if (!line_end.has_value()) {
            return std::nullopt;
        }

        const std::string length_token = buffer_.substr(start + 1, *line_end - (start + 1));
        const std::int64_t length = parse_integer_token(length_token);
        if (length < -1) {
            throw std::runtime_error("invalid bulk string length");
        }

        if (length == -1) {
            return ParseResult{RespValue::make_null(), *line_end + 2 - start};
        }

        const std::size_t payload_start = *line_end + 2;
        const std::size_t payload_end = payload_start + static_cast<std::size_t>(length);
        if (payload_end + 2 > buffer_.size()) {
            return std::nullopt;
        }
        if (buffer_.compare(payload_end, 2, "\r\n") != 0) {
            throw std::runtime_error("bulk string missing terminator");
        }

        ParseResult result;
        result.value = RespValue::make_bulk_string(buffer_.substr(payload_start, static_cast<std::size_t>(length)));
        result.consumed = payload_end + 2 - start;
        return result;
    }

    if (prefix == '*') {
        const auto line_end = find_crlf(start + 1);
        if (!line_end.has_value()) {
            return std::nullopt;
        }

        const std::string count_token = buffer_.substr(start + 1, *line_end - (start + 1));
        const std::int64_t count = parse_integer_token(count_token);
        if (count < -1) {
            throw std::runtime_error("invalid array length");
        }
        if (count == -1) {
            return ParseResult{RespValue::make_null(), *line_end + 2 - start};
        }

        std::vector<RespValue> values;
        values.reserve(static_cast<std::size_t>(count));
        std::size_t cursor = *line_end + 2;
        for (std::int64_t index = 0; index < count; ++index) {
            const auto nested = parse_value(cursor);
            if (!nested.has_value()) {
                return std::nullopt;
            }
            values.push_back(nested->value);
            cursor += nested->consumed;
        }
        return ParseResult{RespValue::make_array(std::move(values)), cursor - start};
    }

    throw std::runtime_error("unknown RESP type");
}

std::optional<std::size_t> RespParser::find_crlf(std::size_t start) const {
    for (std::size_t index = start; index + 1 < buffer_.size(); ++index) {
        if (buffer_[index] == '\r' && buffer_[index + 1] == '\n') {
            return index;
        }
    }
    return std::nullopt;
}

}  // namespace mini_redis::protocol
