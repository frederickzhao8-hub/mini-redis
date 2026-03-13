#pragma once

#include <string>
#include <vector>

#include "mini_redis/protocol/resp_parser.h"
#include "mini_redis/protocol/resp_value.h"

namespace mini_redis::client {

class RespClient {
public:
    RespClient(std::string host, int port);
    ~RespClient();

    RespClient(const RespClient&) = delete;
    RespClient& operator=(const RespClient&) = delete;

    void connect();
    void close();
    bool connected() const noexcept;

    protocol::RespValue command(const std::vector<std::string>& args);
    void send_pipeline(const std::vector<std::vector<std::string>>& commands);
    std::vector<protocol::RespValue> read_responses(std::size_t count);

private:
    std::string encode_command(const std::vector<std::string>& args) const;
    protocol::RespValue read_one();

    std::string host_;
    int port_;
    int fd_ = -1;
    protocol::RespParser parser_;
};

}  // namespace mini_redis::client
