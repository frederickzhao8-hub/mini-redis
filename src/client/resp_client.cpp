#include "mini_redis/client/resp_client.h"

#include <sys/socket.h>
#include <unistd.h>

#include <stdexcept>

#include "mini_redis/net/socket_utils.h"
#include "mini_redis/protocol/resp_writer.h"

namespace mini_redis::client {

RespClient::RespClient(std::string host, int port) : host_(std::move(host)), port_(port) {}

RespClient::~RespClient() {
    close();
}

void RespClient::connect() {
    if (fd_ >= 0) {
        return;
    }
    fd_ = net::connect_socket(host_, port_);
}

void RespClient::close() {
    if (fd_ >= 0) {
        ::shutdown(fd_, SHUT_RDWR);
        net::close_socket(fd_);
        fd_ = -1;
    }
}

bool RespClient::connected() const noexcept {
    return fd_ >= 0;
}

protocol::RespValue RespClient::command(const std::vector<std::string>& args) {
    if (!connected()) {
        connect();
    }
    const std::string payload = encode_command(args);
    if (!net::send_all(fd_, payload)) {
        throw std::runtime_error("failed to send command");
    }
    return read_one();
}

void RespClient::send_pipeline(const std::vector<std::vector<std::string>>& commands) {
    if (!connected()) {
        connect();
    }

    std::string payload;
    for (const auto& command_args : commands) {
        payload += encode_command(command_args);
    }
    if (!net::send_all(fd_, payload)) {
        throw std::runtime_error("failed to send pipeline");
    }
}

std::vector<protocol::RespValue> RespClient::read_responses(std::size_t count) {
    std::vector<protocol::RespValue> responses;
    responses.reserve(count);
    for (std::size_t index = 0; index < count; ++index) {
        responses.push_back(read_one());
    }
    return responses;
}

std::string RespClient::encode_command(const std::vector<std::string>& args) const {
    return protocol::RespWriter::serialize(protocol::RespValue::make_array([&args]() {
        std::vector<protocol::RespValue> values;
        values.reserve(args.size());
        for (const auto& arg : args) {
            values.push_back(protocol::RespValue::make_bulk_string(arg));
        }
        return values;
    }()));
}

protocol::RespValue RespClient::read_one() {
    std::string buffer;
    buffer.resize(8192);
    while (true) {
        if (auto value = parser_.next(); value.has_value()) {
            return *value;
        }
        const ssize_t bytes_read = ::recv(fd_, buffer.data(), buffer.size(), 0);
        if (bytes_read <= 0) {
            throw std::runtime_error("connection closed while reading response");
        }
        parser_.append(std::string_view(buffer.data(), static_cast<std::size_t>(bytes_read)));
    }
}

}  // namespace mini_redis::client
