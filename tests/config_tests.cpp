#include <cstdio>
#include <fstream>
#include <string>

#include "mini_redis/config/config.h"
#include "test_framework.h"

TEST(ConfigLoaderReadsKeyValueFile) {
    const std::string path = "/tmp/mini_redis_config_test.conf";
    {
        std::ofstream output(path);
        output << "# sample\n"
               << "bind_address = 0.0.0.0\n"
               << "port = 6380\n"
               << "worker_threads = 8\n"
               << "max_keys = 500\n"
               << "listen_backlog = 256\n"
               << "socket_read_buffer = 4096\n"
               << "expiration_check_interval_ms = 200\n"
               << "log_level = debug\n";
    }

    const auto config = mini_redis::config::ConfigLoader::load_from_file(path);
    EXPECT_EQ(config.bind_address, std::string("0.0.0.0"));
    EXPECT_EQ(config.port, 6380);
    EXPECT_EQ(config.worker_threads, static_cast<std::size_t>(8));
    EXPECT_EQ(config.max_keys, static_cast<std::size_t>(500));
    EXPECT_EQ(config.listen_backlog, 256);
    EXPECT_EQ(config.socket_read_buffer, 4096);
    EXPECT_EQ(config.expiration_check_interval_ms, 200);
    EXPECT_EQ(static_cast<int>(config.log_level),
              static_cast<int>(mini_redis::config::LogLevel::Debug));

    std::remove(path.c_str());
}
