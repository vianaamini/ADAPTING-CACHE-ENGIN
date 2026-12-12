#include "cache.hpp"
using namespace std;

Cache::Cache(size_t capacity, Policy policy)
    : capacity_(capacity), policy_(policy) {}

optional<string> Cache::get(const string& key) {

    auto k = map_.find(key);
    if(k != map_.end())
    {
        stats_.hits++;
        lruList_.moveToFront(k->second.lruNode);
        return k->second.value;

    }
    else 
    {
        stats_.misses++;
        return nullopt;
    }
}

void Cache::put(const string& key, const string& value) {
    if (capacity_ == 0) return;

    auto k = map_.find(key);
    if (k != map_.end()) {
        k->second.value = value;
        lruList_.moveToFront(k->second.lruNode);
        return;
    }
    if (map_.size() >= capacity_) {
        string victim;

        if (policy_ == Policy::FIFO) {
            victim = fifoList_.popFront();
            lruList_.removeNode(map_[victim].lruNode);
        } else {
            victim = lruList_.popBack();
            fifoList_.removeNode(map_[victim].fifoNode);
        }

        map_.erase(victim);
        stats_.evictions++;
    }
    Node* fifoNode = fifoList_.insertBack(key, "");
    Node* lruNode = lruList_.insertFront(key, "");
    map_[key] = {value, fifoNode, lruNode};
}

bool Cache::remove(const string& key) {
    auto k = map_.find(key);
    if (k != map_.end())
    {
        fifoList_.removeNode(k->second.fifoNode);
        lruList_.removeNode(k->second.lruNode);
        map_.erase(k);
        return true;

    }
    else 
    {
        return false;
    }
}

void Cache::clear() {
    fifoList_.clear();
    lruList_.clear();
    map_.clear();
}

Stats Cache::stats() const {
    return stats_;
}

size_t Cache::size() const {
    return map_.size();
}


vector<pair<string, string>> Cache::entries() const {
   
    vector<pair<string, string>> result;
    result.reserve(map_.size());

    if (policy_ == Policy::FIFO) {
        for (const auto& [k, v] : fifoList_.getEntries()) {
            auto it = map_.find(k);
            if (it != map_.end()) {
                result.emplace_back(k, it->second.value);
            }
        }
    } else {
        for (const auto& [k, v] : lruList_.getEntries()) {
            auto it = map_.find(k);
            if (it != map_.end()) {
                result.emplace_back(k, it->second.value);
            }
        }
    }

    return result;
}


void Cache::setPolicy(Policy policy) {
    policy_ = policy;
}

Policy Cache::policy() const {
    return policy_;
}

size_t Cache::capacity() const {
    return capacity_;
}