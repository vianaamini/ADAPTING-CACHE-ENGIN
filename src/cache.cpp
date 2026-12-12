#include "cache.hpp"
using namespace std;

Cache::Cache(size_t capacity, Policy policy)
    : capacity_(capacity), policy_(policy) {}

optional<string> Cache::get(const string& key) {
    return nullopt;
}

void Cache::put(const string& key, const string& value) {
}

bool Cache::remove(const string& key) {
    return false;
}

void Cache::clear() {
}

Stats Cache::stats() const {
    return stats_;
}

size_t Cache::size() const {
    return 0;
}

vector<pair<string, string>> Cache::entries() const {
    return {};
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