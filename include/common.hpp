#pragma once
#include <cstddef>
#include <optional>
#include <string>
#include <utility>
#include <vector>
using namespace std;

enum class Policy { FIFO, LRU };

struct Stats {
    size_t hits = 0;
    size_t misses = 0;
    size_t evictions = 0;
};

struct Request {
    enum Type { GET, PUT, REMOVE } type;
    string key;
    string value;
};

class ICache {
public:
    virtual ~ICache();
    virtual optional<string> get(const string& key) = 0;
    virtual void put(const string& key, const string& value) = 0;
    virtual bool remove(const string& key) = 0;
    virtual void clear() = 0;
    virtual Stats stats() const = 0;
    virtual size_t size() const = 0;
    virtual vector<pair<string, string>> entries() const = 0;
};