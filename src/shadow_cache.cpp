
#include "shadow_cache.hpp"
#include <stdexcept>

ShadowResult ShadowCache::run(
    const std::vector<std::string>& requests,
    size_t capacity,
    Policy policy
) {
    if (capacity == 0) {
        throw std::invalid_argument("Capacity must be positive");
    }

    Cache cache(capacity, policy);

    for (const std::string& key : requests) {

        auto result = cache.get(key);

        if (!result.has_value()) {
            cache.put(key, "");
        }
    }

    ShadowResult result;

    result.stats = cache.stats();

    size_t total = result.stats.hits + result.stats.misses;

    if (total > 0) {
        result.hitRate =
            (static_cast<double>(result.stats.hits) / total) * 100.0;
    }

    return result;
}

ShadowComparison ShadowCache::compare(
    const std::vector<std::string>& requests,
    size_t capacity
) {
    ShadowComparison result;

    result.fifo = run(requests, capacity, Policy::FIFO);

    result.lru = run(requests, capacity, Policy::LRU);

    return result;
}
