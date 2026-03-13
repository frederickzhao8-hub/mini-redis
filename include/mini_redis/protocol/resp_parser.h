#pragma once

#include <optional>
#include <string>
#include <string_view>

#include "mini_redis/protocol/resp_value.h"

namespace mini_redis::protocol {

class RespParser {
public:
    void append(std::string_view chunk);
    std::optional<RespValue> next();
    std::size_t buffered_bytes() const noexcept;

private:
    struct ParseResult {
        RespValue value;
        std::size_t consumed = 0;
    };

    std::optional<ParseResult> parse_value(std::size_t start) const;
    std::optional<std::size_t> find_crlf(std::size_t start) const;

    std::string buffer_;
};

}  // namespace mini_redis::protocol
