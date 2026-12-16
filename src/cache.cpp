#include "cache.hpp"
#include <algorithm>
#include <stdexcept>
using namespace std;

Cache::Cache(long long capacity, Policy policy)
    : capacity_(static_cast<size_t>(capacity)), policy_(policy) {
    if (capacity <= 0) {
        throw invalid_argument("Capacity must be positive");
    }
}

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

    const Doublelinklist& list =
        (policy_ == Policy::FIFO) ? fifoList_ : lruList_;

    for (const auto& item : list.getEntries()) {
        auto it = map_.find(item.first);
        if (it != map_.end()) {
            result.emplace_back(item.first, it->second.value);
        }
    }

    if (policy_ == Policy::LRU) {
        reverse(result.begin(), result.end());
    }

    return result;
}

void Cache::resetStats()
{
    stats_ = Stats();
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