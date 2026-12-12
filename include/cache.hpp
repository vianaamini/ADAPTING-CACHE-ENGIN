#pragma once
#include "common.hpp"
using namespace std;

class Cache : public ICache {
public:
    Cache(size_t capacity, Policy policy);

    optional<string> get(const string& key) override;
    void put(const string& key, const string& value) override;
    bool remove(const string& key) override;
    void clear() override;
    Stats stats() const override;
    size_t size() const override;
    vector<pair<string, string>> entries() const override;

    void setPolicy(Policy policy);
    Policy policy() const;
    size_t capacity() const;

private:
    size_t capacity_;
    Policy policy_;
    Stats stats_;
};