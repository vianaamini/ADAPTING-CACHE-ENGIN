
#include "adaptive.hpp"

#include <stdexcept>

AdaptiveController::AdaptiveController(
    size_t windowSize,
    size_t evaluationInterval
)
    : window_(static_cast<int>(windowSize)),
      windowSize_(windowSize),
      evaluationInterval_(evaluationInterval),
      totalRequests_(0),
      policyChanges_(0),
      evaluations_(0),
      hasEvaluation_(false) {

    if (windowSize == 0 || evaluationInterval == 0) {
        throw std::invalid_argument(
            "Window size and evaluation interval must be positive"
        );
    }
}

bool AdaptiveController::onGet(
    const std::string& key,
    Cache& mainCache
) {
    window_.push(key);
    totalRequests_++;

    if (totalRequests_ < windowSize_) {
        return false;
    }

    size_t requestsAfterFirstWindow =
        totalRequests_ - windowSize_;

    if (requestsAfterFirstWindow % evaluationInterval_ != 0) {
        return false;
    }

    lastComparison_ = ShadowCache::compare(
        window_.getAll(),
        mainCache.capacity()
    );

    evaluations_++;
    hasEvaluation_ = true;

    Policy currentPolicy = mainCache.policy();
    Policy bestPolicy = currentPolicy;

    if (lastComparison_.fifo.stats.hits >
        lastComparison_.lru.stats.hits) {

        bestPolicy = Policy::FIFO;
    }
    else if (lastComparison_.lru.stats.hits >
             lastComparison_.fifo.stats.hits) {

        bestPolicy = Policy::LRU;
    }

    if (bestPolicy != currentPolicy) {
        mainCache.setPolicy(bestPolicy);
        policyChanges_++;
    }

    return true;
}

size_t AdaptiveController::getPolicyChanges() const {
    return policyChanges_;
}

size_t AdaptiveController::getEvaluations() const {
    return evaluations_;
}

size_t AdaptiveController::getTotalRequests() const {
    return totalRequests_;
}

const ShadowComparison&
AdaptiveController::getLastComparison() const {
    return lastComparison_;
}

bool AdaptiveController::hasEvaluation() const {
    return hasEvaluation_;
}

void AdaptiveController::reset() {
    window_.clear();

    totalRequests_ = 0;
    policyChanges_ = 0;
    evaluations_ = 0;

    hasEvaluation_ = false;
    lastComparison_ = ShadowComparison{};
}
