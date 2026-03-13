#pragma once

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <list>
#include <mutex>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

namespace mini_redis::storage {

enum class SetCondition {
    None,
    OnlyIfAbsent,
    OnlyIfPresent
};

struct SetOptions {
    std::optional<std::chrono::milliseconds> ttl;
    SetCondition condition = SetCondition::None;
};

enum class SetResult {
    Inserted,
    Updated,
    ConditionNotMet
};

struct StoreStats {
    std::size_t key_count = 0;
    std::uint64_t hits = 0;
    std::uint64_t misses = 0;
    std::uint64_t evictions = 0;
    std::uint64_t expired = 0;
};

class KeyValueStore {
public:
    explicit KeyValueStore(std::size_t max_keys);

    SetResult set(const std::string& key, const std::string& value, const SetOptions& options = {});
    std::optional<std::string> get(const std::string& key);
    bool del(const std::string& key);
    std::size_t del_many(const std::vector<std::string>& keys);
    bool exists(const std::string& key);
    std::size_t exists_many(const std::vector<std::string>& keys);
    bool expire(const std::string& key, std::chrono::milliseconds ttl);
    std::int64_t ttl_seconds(const std::string& key);
    std::size_t size() const;
    std::size_t purge_expired();
    StoreStats stats() const;

private:
    struct Entry {
        std::string value;
        std::optional<std::chrono::steady_clock::time_point> expires_at;
        std::list<std::string>::iterator lru_it;
    };

    bool is_expired(const Entry& entry, std::chrono::steady_clock::time_point now) const;
    void touch_lru(const std::string& key, Entry& entry);
    bool erase_locked(const std::string& key);
    std::size_t purge_expired_locked(std::chrono::steady_clock::time_point now);
    void evict_if_needed_locked(std::size_t incoming_count);

    std::size_t max_keys_;
    mutable std::mutex mutex_;
    std::list<std::string> lru_;
    std::unordered_map<std::string, Entry> entries_;
    std::uint64_t hits_ = 0;
    std::uint64_t misses_ = 0;
    std::uint64_t evictions_ = 0;
    std::uint64_t expired_ = 0;
};

}  // namespace mini_redis::storage
