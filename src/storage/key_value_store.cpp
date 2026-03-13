#include "mini_redis/storage/key_value_store.h"

#include <algorithm>
#include <cmath>

namespace mini_redis::storage {

KeyValueStore::KeyValueStore(std::size_t max_keys) : max_keys_(max_keys) {}

SetResult KeyValueStore::set(const std::string& key, const std::string& value, const SetOptions& options) {
    const auto now = std::chrono::steady_clock::now();
    std::lock_guard<std::mutex> lock(mutex_);

    auto it = entries_.find(key);
    if (it != entries_.end() && is_expired(it->second, now)) {
        lru_.erase(it->second.lru_it);
        entries_.erase(it);
        ++expired_;
        it = entries_.end();
    }

    if (options.condition == SetCondition::OnlyIfAbsent && it != entries_.end()) {
        return SetResult::ConditionNotMet;
    }
    if (options.condition == SetCondition::OnlyIfPresent && it == entries_.end()) {
        return SetResult::ConditionNotMet;
    }

    if (it == entries_.end()) {
        evict_if_needed_locked(1);
        lru_.push_front(key);
        Entry entry;
        entry.value = value;
        entry.expires_at = options.ttl.has_value() ? std::make_optional(now + *options.ttl) : std::nullopt;
        entry.lru_it = lru_.begin();
        entries_.emplace(key, std::move(entry));
        return SetResult::Inserted;
    }

    it->second.value = value;
    it->second.expires_at = options.ttl.has_value() ? std::make_optional(now + *options.ttl) : std::nullopt;
    touch_lru(key, it->second);
    return SetResult::Updated;
}

std::optional<std::string> KeyValueStore::get(const std::string& key) {
    const auto now = std::chrono::steady_clock::now();
    std::lock_guard<std::mutex> lock(mutex_);

    auto it = entries_.find(key);
    if (it == entries_.end()) {
        ++misses_;
        return std::nullopt;
    }
    if (is_expired(it->second, now)) {
        lru_.erase(it->second.lru_it);
        entries_.erase(it);
        ++misses_;
        ++expired_;
        return std::nullopt;
    }

    touch_lru(key, it->second);
    ++hits_;
    return it->second.value;
}

bool KeyValueStore::del(const std::string& key) {
    std::lock_guard<std::mutex> lock(mutex_);
    return erase_locked(key);
}

std::size_t KeyValueStore::del_many(const std::vector<std::string>& keys) {
    std::lock_guard<std::mutex> lock(mutex_);
    std::size_t deleted = 0;
    for (const auto& key : keys) {
        if (erase_locked(key)) {
            ++deleted;
        }
    }
    return deleted;
}

bool KeyValueStore::exists(const std::string& key) {
    const auto now = std::chrono::steady_clock::now();
    std::lock_guard<std::mutex> lock(mutex_);
    auto it = entries_.find(key);
    if (it == entries_.end()) {
        return false;
    }
    if (is_expired(it->second, now)) {
        lru_.erase(it->second.lru_it);
        entries_.erase(it);
        ++expired_;
        return false;
    }
    touch_lru(key, it->second);
    return true;
}

std::size_t KeyValueStore::exists_many(const std::vector<std::string>& keys) {
    std::size_t count = 0;
    for (const auto& key : keys) {
        if (exists(key)) {
            ++count;
        }
    }
    return count;
}

bool KeyValueStore::expire(const std::string& key, std::chrono::milliseconds ttl) {
    const auto now = std::chrono::steady_clock::now();
    std::lock_guard<std::mutex> lock(mutex_);
    auto it = entries_.find(key);
    if (it == entries_.end()) {
        return false;
    }
    if (is_expired(it->second, now)) {
        lru_.erase(it->second.lru_it);
        entries_.erase(it);
        ++expired_;
        return false;
    }
    it->second.expires_at = now + ttl;
    touch_lru(key, it->second);
    return true;
}

std::int64_t KeyValueStore::ttl_seconds(const std::string& key) {
    const auto now = std::chrono::steady_clock::now();
    std::lock_guard<std::mutex> lock(mutex_);
    auto it = entries_.find(key);
    if (it == entries_.end()) {
        return -2;
    }
    if (is_expired(it->second, now)) {
        lru_.erase(it->second.lru_it);
        entries_.erase(it);
        ++expired_;
        return -2;
    }
    if (!it->second.expires_at.has_value()) {
        return -1;
    }
    const auto remaining = std::chrono::duration_cast<std::chrono::seconds>(*it->second.expires_at - now).count();
    return std::max<std::int64_t>(0, remaining);
}

std::size_t KeyValueStore::size() const {
    std::lock_guard<std::mutex> lock(mutex_);
    return entries_.size();
}

std::size_t KeyValueStore::purge_expired() {
    const auto now = std::chrono::steady_clock::now();
    std::lock_guard<std::mutex> lock(mutex_);
    return purge_expired_locked(now);
}

StoreStats KeyValueStore::stats() const {
    std::lock_guard<std::mutex> lock(mutex_);
    StoreStats stats;
    stats.key_count = entries_.size();
    stats.hits = hits_;
    stats.misses = misses_;
    stats.evictions = evictions_;
    stats.expired = expired_;
    return stats;
}

bool KeyValueStore::is_expired(const Entry& entry, std::chrono::steady_clock::time_point now) const {
    return entry.expires_at.has_value() && *entry.expires_at <= now;
}

void KeyValueStore::touch_lru(const std::string& key, Entry& entry) {
    lru_.erase(entry.lru_it);
    lru_.push_front(key);
    entry.lru_it = lru_.begin();
}

bool KeyValueStore::erase_locked(const std::string& key) {
    auto it = entries_.find(key);
    if (it == entries_.end()) {
        return false;
    }
    lru_.erase(it->second.lru_it);
    entries_.erase(it);
    return true;
}

void KeyValueStore::evict_if_needed_locked(std::size_t incoming_count) {
    purge_expired_locked(std::chrono::steady_clock::now());

    while (entries_.size() + incoming_count > max_keys_ && !lru_.empty()) {
        const std::string victim = lru_.back();
        lru_.pop_back();
        entries_.erase(victim);
        ++evictions_;
    }
}

std::size_t KeyValueStore::purge_expired_locked(std::chrono::steady_clock::time_point now) {
    std::size_t removed = 0;
    for (auto it = entries_.begin(); it != entries_.end();) {
        if (is_expired(it->second, now)) {
            lru_.erase(it->second.lru_it);
            it = entries_.erase(it);
            ++removed;
            ++expired_;
        } else {
            ++it;
        }
    }
    return removed;
}

}  // namespace mini_redis::storage
