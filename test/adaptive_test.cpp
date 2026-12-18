#include "catch_amalgamated.hpp"
#include "adaptive.hpp"
#include "ring_buffer.hpp"
#include "shadow_cache.hpp"

#include <stdexcept>
#include <string>
#include <vector>

TEST_CASE("RingBuffer starts empty") {
    RingBuffer buffer(3);

    CHECK(buffer.isEmpty());
    CHECK_FALSE(buffer.isFull());
    CHECK(buffer.getSize() == 0);
    CHECK(buffer.getCapacity() == 3);
    CHECK(buffer.getAll().empty());
}

TEST_CASE("RingBuffer preserves insertion order before it is full") {
    RingBuffer buffer(3);
    buffer.push("A");
    buffer.push("B");

    CHECK_FALSE(buffer.isEmpty());
    CHECK_FALSE(buffer.isFull());
    CHECK(buffer.getSize() == 2);
    CHECK(buffer.getAll() == std::vector<std::string>{"A", "B"});
}

TEST_CASE("RingBuffer overwrites the oldest item when full") {
    RingBuffer buffer(3);
    buffer.push("A");
    buffer.push("B");
    buffer.push("C");

    REQUIRE(buffer.isFull());
    buffer.push("D");
    CHECK(buffer.getAll() == std::vector<std::string>{"B", "C", "D"});

    buffer.push("E");
    CHECK(buffer.getAll() == std::vector<std::string>{"C", "D", "E"});
    CHECK(buffer.getSize() == 3);
}

TEST_CASE("RingBuffer clear allows reuse") {
    RingBuffer buffer(2);
    buffer.push("A");
    buffer.push("B");
    buffer.clear();

    CHECK(buffer.isEmpty());
    CHECK_FALSE(buffer.isFull());
    CHECK(buffer.getAll().empty());

    buffer.push("X");
    CHECK(buffer.getAll() == std::vector<std::string>{"X"});
}

TEST_CASE("RingBuffer rejects zero capacity") {
    REQUIRE_THROWS_AS(RingBuffer(0), std::invalid_argument);
}

TEST_CASE("ShadowCache compares FIFO and LRU on the same requests") {
    const std::vector<std::string> requests = {
        "A", "B", "C", "A", "D", "B"
    };

    const ShadowComparison result = ShadowCache::compare(requests, 3);

    CHECK(result.fifo.stats.hits == 2);
    CHECK(result.fifo.stats.misses == 4);
    CHECK(result.fifo.stats.evictions == 1);
    CHECK(result.fifo.hitRate == Catch::Approx(100.0 / 3.0));

    CHECK(result.lru.stats.hits == 1);
    CHECK(result.lru.stats.misses == 5);
    CHECK(result.lru.stats.evictions == 2);
    CHECK(result.lru.hitRate == Catch::Approx(100.0 / 6.0));
}

TEST_CASE("ShadowCache can report LRU as the better policy") {
    const std::vector<std::string> requests = {
        "A", "B", "C", "A", "D", "A"
    };

    const ShadowComparison result = ShadowCache::compare(requests, 3);

    CHECK(result.lru.stats.hits == 2);
    CHECK(result.fifo.stats.hits == 1);
    CHECK(result.lru.hitRate > result.fifo.hitRate);
}

TEST_CASE("ShadowCache rejects zero capacity") {
    REQUIRE_THROWS_AS(
        ShadowCache::compare({"A", "B"}, 0),
        std::invalid_argument
    );
}

TEST_CASE("AdaptiveController does not evaluate before the first full window") {
    Cache mainCache(3, Policy::LRU);
    AdaptiveController adaptive(3, 2);

    CHECK_FALSE(adaptive.hasEvaluation());
    CHECK_FALSE(adaptive.onGet("A", mainCache));
    CHECK_FALSE(adaptive.onGet("B", mainCache));
    CHECK(adaptive.getEvaluations() == 0);
    CHECK_FALSE(adaptive.hasEvaluation());
}

TEST_CASE("AdaptiveController evaluates after the first full window") {
    Cache mainCache(3, Policy::LRU);
    AdaptiveController adaptive(6, 2);
    const std::vector<std::string> requests = {
        "A", "B", "C", "A", "D", "B"
    };

    bool evaluated = false;
    for (const std::string& key : requests) {
        evaluated = adaptive.onGet(key, mainCache) || evaluated;
    }

    CHECK(evaluated);
    CHECK(adaptive.hasEvaluation());
    CHECK(adaptive.getEvaluations() == 1);
    CHECK(adaptive.getTotalRequests() == 6);
    CHECK(mainCache.policy() == Policy::FIFO);
    CHECK(adaptive.getPolicyChanges() == 1);
    CHECK(adaptive.getLastComparison().fifo.stats.hits == 2);
    CHECK(adaptive.getLastComparison().lru.stats.hits == 1);
}

TEST_CASE("AdaptiveController selects LRU when LRU has more hits") {
    Cache mainCache(3, Policy::FIFO);
    AdaptiveController adaptive(6, 2);
    const std::vector<std::string> requests = {
        "A", "B", "C", "A", "D", "A"
    };

    for (const std::string& key : requests) {
        adaptive.onGet(key, mainCache);
    }

    CHECK(mainCache.policy() == Policy::LRU);
    CHECK(adaptive.getPolicyChanges() == 1);
    CHECK(adaptive.getLastComparison().lru.stats.hits == 2);
    CHECK(adaptive.getLastComparison().fifo.stats.hits == 1);
}

TEST_CASE("AdaptiveController keeps the current policy when results tie") {
    Cache mainCache(3, Policy::LRU);
    AdaptiveController adaptive(3, 1);
    const std::vector<std::string> requests = {"A", "B", "C"};

    for (const std::string& key : requests) {
        adaptive.onGet(key, mainCache);
    }

    CHECK(adaptive.hasEvaluation());
    CHECK(adaptive.getLastComparison().fifo.stats.hits == 0);
    CHECK(adaptive.getLastComparison().lru.stats.hits == 0);
    CHECK(mainCache.policy() == Policy::LRU);
    CHECK(adaptive.getPolicyChanges() == 0);
}

TEST_CASE("AdaptiveController evaluates again after each interval") {
    Cache mainCache(3, Policy::FIFO);
    AdaptiveController adaptive(3, 2);
    const std::vector<std::string> requests = {
        "A", "B", "C", "A", "D", "B", "C"
    };

    std::vector<std::size_t> evaluationPoints;
    for (std::size_t i = 0; i < requests.size(); ++i) {
        if (adaptive.onGet(requests[i], mainCache)) {
            evaluationPoints.push_back(i + 1);
        }
    }

    CHECK(evaluationPoints == std::vector<std::size_t>{3, 5, 7});
    CHECK(adaptive.getEvaluations() == 3);
    CHECK(adaptive.getTotalRequests() == 7);
}

TEST_CASE("AdaptiveController compares only the most recent window") {
    Cache mainCache(2, Policy::FIFO);
    AdaptiveController adaptive(3, 1);

    adaptive.onGet("A", mainCache);
    adaptive.onGet("B", mainCache);
    adaptive.onGet("A", mainCache);

    REQUIRE(adaptive.getEvaluations() == 1);
    CHECK(adaptive.getLastComparison().fifo.stats.hits == 1);
    CHECK(adaptive.getLastComparison().lru.stats.hits == 1);

    adaptive.onGet("C", mainCache);

    REQUIRE(adaptive.getEvaluations() == 2);
    CHECK(adaptive.getLastComparison().fifo.stats.hits == 0);
    CHECK(adaptive.getLastComparison().lru.stats.hits == 0);
}

TEST_CASE("Adaptive shadow evaluations do not change main cache statistics or contents") {
    Cache mainCache(3, Policy::LRU);
    mainCache.put("X", "100");
    mainCache.get("X");
    mainCache.get("missing");

    const auto entriesBefore = mainCache.entries();
    const Stats statsBefore = mainCache.stats();

    AdaptiveController adaptive(3, 1);
    adaptive.onGet("A", mainCache);
    adaptive.onGet("B", mainCache);
    adaptive.onGet("C", mainCache);

    CHECK(mainCache.entries() == entriesBefore);
    CHECK(mainCache.stats().hits == statsBefore.hits);
    CHECK(mainCache.stats().misses == statsBefore.misses);
    CHECK(mainCache.stats().evictions == statsBefore.evictions);
}

TEST_CASE("AdaptiveController reset clears its own state") {
    Cache mainCache(3, Policy::LRU);
    AdaptiveController adaptive(3, 1);

    adaptive.onGet("A", mainCache);
    adaptive.onGet("B", mainCache);
    adaptive.onGet("C", mainCache);

    REQUIRE(adaptive.hasEvaluation());
    adaptive.reset();

    CHECK_FALSE(adaptive.hasEvaluation());
    CHECK(adaptive.getTotalRequests() == 0);
    CHECK(adaptive.getEvaluations() == 0);
    CHECK(adaptive.getPolicyChanges() == 0);
    CHECK(adaptive.getLastComparison().fifo.stats.hits == 0);
    CHECK(adaptive.getLastComparison().lru.stats.hits == 0);
}

TEST_CASE("AdaptiveController rejects invalid window settings") {
    REQUIRE_THROWS_AS(AdaptiveController(0, 1), std::invalid_argument);
    REQUIRE_THROWS_AS(AdaptiveController(1, 0), std::invalid_argument);
}
