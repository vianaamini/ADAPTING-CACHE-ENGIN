#include "runner.hpp"
#include <iostream>
#include <stdexcept>

RunSummary WorkloadRunner::replayRequests(
    const std::vector<Request> &requests,
    size_t capacity,
    Policy initialPolicy,
    bool adaptiveMode,
    size_t windowSize,
    size_t evaluationInterval,
    bool verbose)
{
    if (capacity == 0)
    {
        throw std::invalid_argument("Capacity must be positive");
    }

    Cache cache(capacity, initialPolicy);
    AdaptiveController controller(windowSize, evaluationInterval);

    size_t getCount = 0;

    for (size_t i = 0; i < requests.size(); ++i)
    {
        const Request &req = requests[i];
        if (req.type == Request::PUT)
        {
            cache.put(req.key, req.value);
            if (verbose)
            {
                std::cout << "[" << (i + 1) << "] PUT " << req.key << "=" << req.value << "\n";
            }
        }
        else if (req.type == Request::GET)
        {
            getCount++;
            auto val = cache.get(req.key);
            if (!val.has_value())
            {
                cache.put(req.key, "");
            }
            bool switched = false;
            if (adaptiveMode)
            {
                switched = controller.onGet(req.key, cache);
            }
            if (verbose)
            {
                std::cout << "[" << (i + 1) << "] GET " << req.key << " -> "
                          << (val.has_value() ? ("HIT (" + *val + ")") : "MISS");
                if (adaptiveMode && switched)
                {
                    std::cout << " [EVALUATED -> " << (cache.policy() == Policy::FIFO ? "FIFO" : "LRU")
                              << ", switches=" << controller.getPolicyChanges() << "]";
                }
                std::cout << "\n";
            }
        }
        else if (req.type == Request::REMOVE)
        {
            bool removed = cache.remove(req.key);
            if (verbose)
            {
                std::cout << "[" << (i + 1) << "] REMOVE " << req.key << " -> "
                          << (removed ? "OK" : "NOT FOUND") << "\n";
            }
        }
    }

    RunSummary summary;
    summary.capacity = capacity;
    summary.totalRequests = requests.size();
    summary.getRequests = getCount;
    summary.stats = cache.stats();

    size_t totalGets = summary.stats.hits + summary.stats.misses;
    if (totalGets > 0)
    {
        summary.hasHitRate = true;
        summary.hitRate = (static_cast<double>(summary.stats.hits) / static_cast<double>(totalGets)) * 100.0;
    }
    else
    {
        summary.hasHitRate = false;
        summary.hitRate = 0.0;
    }

    if (adaptiveMode)
    {
        summary.modeLabel = "ADAPTIVE";
        summary.policyChanges = controller.getPolicyChanges();
        summary.evaluations = controller.getEvaluations();
    }
    else
    {
        summary.modeLabel = (initialPolicy == Policy::FIFO) ? "FIFO" : "LRU";
        summary.policyChanges = 0;
        summary.evaluations = 0;
    }

    return summary;
}

CompareResult WorkloadRunner::compareRequests(
    const std::vector<Request> &requests,
    size_t capacity,
    size_t windowSize,
    size_t evaluationInterval)
{
    if (capacity == 0)
    {
        throw std::invalid_argument("Capacity must be positive");
    }

    CompareResult result;
    result.capacity = capacity;
    result.requestCount = requests.size();
    result.fifo = replayRequests(requests, capacity, Policy::FIFO, false, windowSize, evaluationInterval, false);
    result.lru = replayRequests(requests, capacity, Policy::LRU, false, windowSize, evaluationInterval, false);
    result.adaptive = replayRequests(requests, capacity, Policy::FIFO, true, windowSize, evaluationInterval, false);
    return result;
}