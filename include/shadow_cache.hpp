
#pragma once

#include "cache.hpp"
#include <vector>
#include <string>

struct ShadowResult {
    Stats stats;
    double hitRate = 0.0;
};

struct ShadowComparison {
    ShadowResult fifo;
    ShadowResult lru;
};

class ShadowCache {
public:
    static ShadowComparison compare(
        const std::vector<std::string>& requests,
        size_t capacity
    );

private:
    static ShadowResult run(
        const std::vector<std::string>& requests,
        size_t capacity,
        Policy policy
    );
};
