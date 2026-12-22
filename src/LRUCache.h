#pragma once
#include <cstddef>
#include <list>
#include <string>
#include <unordered_map>
#include <utility>

// Keeps the most recently used values. Both operations are O(1): the list
// orders entries by use, and the map finds an entry's place in the list.
template <class Value>
class LRUCache {
public:
    explicit LRUCache(std::size_t capacity) : capacity_(capacity) {}

    // nullptr if absent. Valid until the next call to put.
    const Value* get(const std::string& key) {
        const auto it = places_.find(key);
        if (it == places_.end()) return nullptr;
        entries_.splice(entries_.begin(), entries_, it->second);
        return &it->second->second;
    }

    void put(const std::string& key, Value value) {
        if (capacity_ == 0) return;
        if (const auto it = places_.find(key); it != places_.end()) {
            entries_.erase(it->second);
            places_.erase(it);
        } else if (entries_.size() == capacity_) {
            places_.erase(entries_.back().first);
            entries_.pop_back();
        }
        entries_.emplace_front(key, std::move(value));
        places_[key] = entries_.begin();
    }

private:
    std::size_t capacity_;
    std::list<std::pair<std::string, Value>> entries_;
    std::unordered_map<std::string, typename std::list<std::pair<std::string, Value>>::iterator> places_;
};
