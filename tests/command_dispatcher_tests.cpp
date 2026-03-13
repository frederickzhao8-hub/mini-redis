#include <string>

#include "mini_redis/config/config.h"
#include "mini_redis/protocol/resp_value.h"
#include "mini_redis/server/command_dispatcher.h"
#include "mini_redis/storage/key_value_store.h"
#include "test_framework.h"

namespace {

mini_redis::protocol::RespValue request(std::initializer_list<std::string> items) {
    std::vector<mini_redis::protocol::RespValue> values;
    values.reserve(items.size());
    for (const auto& item : items) {
        values.push_back(mini_redis::protocol::RespValue::make_bulk_string(item));
    }
    return mini_redis::protocol::RespValue::make_array(std::move(values));
}

}  // namespace

TEST(CommandDispatcherExecutesSetAndGet) {
    mini_redis::config::ServerConfig config;
    mini_redis::storage::KeyValueStore store(10);
    mini_redis::server::CommandDispatcher dispatcher(store, config);

    EXPECT_EQ(dispatcher.dispatch(request({"SET", "name", "codex"})), std::string("+OK\r\n"));
    EXPECT_EQ(dispatcher.dispatch(request({"GET", "name"})), std::string("$5\r\ncodex\r\n"));
}

TEST(CommandDispatcherAppliesNxCondition) {
    mini_redis::config::ServerConfig config;
    mini_redis::storage::KeyValueStore store(10);
    mini_redis::server::CommandDispatcher dispatcher(store, config);

    EXPECT_EQ(dispatcher.dispatch(request({"SET", "name", "first", "NX"})), std::string("+OK\r\n"));
    EXPECT_EQ(dispatcher.dispatch(request({"SET", "name", "second", "NX"})), std::string("$-1\r\n"));
    EXPECT_EQ(dispatcher.dispatch(request({"GET", "name"})), std::string("$5\r\nfirst\r\n"));
}

TEST(CommandDispatcherReturnsInfoPayload) {
    mini_redis::config::ServerConfig config;
    config.port = 6388;
    config.worker_threads = 3;
    mini_redis::storage::KeyValueStore store(10);
    mini_redis::server::CommandDispatcher dispatcher(store, config);

    const std::string response = dispatcher.dispatch(request({"INFO"}));
    EXPECT_TRUE(response.find("port:6388") != std::string::npos);
    EXPECT_TRUE(response.find("threads:3") != std::string::npos);
}
