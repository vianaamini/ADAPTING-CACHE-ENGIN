#pragma once
#include "common.hpp"
#include "dll.hpp"
#include <unordered_map>
#include <utility>
using namespace std;

class Cache : public ICache {
public:
    Cache(long long capacity, Policy policy);

    optional<string> get(const string& key) override;
    void put(const string& key, const string& value) override;
    bool remove(const string& key) override;
    void clear() override;
    Stats stats() const override;
    size_t size() const override;
    vector<pair<string, string>> entries() const override;
    void resetStats();
    void setPolicy(Policy policy);
    Policy policy() const;
    size_t capacity() const;

private:
    size_t capacity_;
    Policy policy_;
    Stats stats_;
       struct Entry {
        string value;
        Node* fifoNode;
        Node* lruNode;
    };

    Doublelinklist fifoList_;
    Doublelinklist lruList_;
    unordered_map<string, Entry> map_;
};