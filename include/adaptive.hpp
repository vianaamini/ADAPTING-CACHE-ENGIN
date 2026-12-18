
#pragma once

#include "cache.hpp"
#include "ring_buffer.hpp"
#include "shadow_cache.hpp"

#include <cstddef>
#include <string>

class AdaptiveController {
private:
    RingBuffer window_;

    size_t windowSize_;
    size_t evaluationInterval_;
    size_t totalRequests_;

    size_t policyChanges_;
    size_t evaluations_;

    bool hasEvaluation_;

    ShadowComparison lastComparison_;

public:
    AdaptiveController(
        size_t windowSize = 100,
        size_t evaluationInterval = 25
    );

    bool onGet(const std::string& key, Cache& mainCache);

    size_t getPolicyChanges() const;

    size_t getEvaluations() const;

    size_t getTotalRequests() const;

    const ShadowComparison& getLastComparison() const;

    bool hasEvaluation() const;

    void reset();
};
