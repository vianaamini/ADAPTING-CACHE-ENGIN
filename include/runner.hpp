#pragma once

#include "adaptive.hpp"
#include "cache.hpp"
#include "common.hpp"
#include <cstddef>
#include <string>
#include <vector>

struct RunSummary
{
    std::string modeLabel;
    size_t capacity = 0;
    size_t totalRequests = 0;
    size_t getRequests = 0;
    Stats stats;
    double hitRate = 0.0;
    bool hasHitRate = false;
    size_t policyChanges = 0;
    size_t evaluations = 0;
};

struct CompareResult
{
    size_t capacity = 0;
    size_t requestCount = 0;
    RunSummary fifo;
    RunSummary lru;
    RunSummary adaptive;
};

class WorkloadRunner
{
public:
    static RunSummary replayRequests(
        const std::vector<Request> &requests,
        size_t capacity,
        Policy initialPolicy,
        bool adaptiveMode,
        size_t windowSize = 100,
        size_t evaluationInterval = 25,
        bool verbose = false);

    static CompareResult compareRequests(
        const std::vector<Request> &requests,
        size_t capacity,
        size_t windowSize = 100,
        size_t evaluationInterval = 25);
};