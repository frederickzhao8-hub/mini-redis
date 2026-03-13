#include <chrono>
#include <thread>

#include "mini_redis/storage/key_value_store.h"
#include "test_framework.h"

TEST(KeyValueStoreReadsAndDeletesValues) {
    mini_redis::storage::KeyValueStore store(10);

    EXPECT_EQ(store.set("alpha", "1"), mini_redis::storage::SetResult::Inserted);
    EXPECT_TRUE(store.get("alpha").has_value());
    EXPECT_EQ(*store.get("alpha"), std::string("1"));
    EXPECT_TRUE(store.del("alpha"));
    EXPECT_FALSE(store.get("alpha").has_value());
}

TEST(KeyValueStoreExpiresTtlValues) {
    mini_redis::storage::KeyValueStore store(10);
    mini_redis::storage::SetOptions options;
    options.ttl = std::chrono::milliseconds(30);

    store.set("temp", "value", options);
    std::this_thread::sleep_for(std::chrono::milliseconds(50));

    EXPECT_FALSE(store.get("temp").has_value());
    EXPECT_EQ(store.ttl_seconds("temp"), static_cast<std::int64_t>(-2));
}

TEST(KeyValueStoreEvictsLeastRecentlyUsedKeys) {
    mini_redis::storage::KeyValueStore store(2);

    store.set("a", "1");
    store.set("b", "2");
    EXPECT_TRUE(store.get("a").has_value());

    store.set("c", "3");

    EXPECT_TRUE(store.get("a").has_value());
    EXPECT_FALSE(store.get("b").has_value());
    EXPECT_TRUE(store.get("c").has_value());
    EXPECT_EQ(store.stats().evictions, static_cast<std::uint64_t>(1));
}
