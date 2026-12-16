#include "workload.hpp"
#include <algorithm>
#include <cctype>
#include <random>
#include <stdexcept>

std::string WorkloadGenerator::typeToString(WorkloadType type)
{
    switch (type)
    {
    case WorkloadType::REPEATED_HOT_SET:
        return "repeated_hot_set";
    case WorkloadType::SEQUENTIAL_SCAN:
        return "sequential_scan";
    case WorkloadType::CHANGING_HOT_SET:
        return "changing_hot_set";
    }
    return "unknown";
}

bool WorkloadGenerator::parseType(const std::string &name, WorkloadType &outType)
{
    std::string lower = name;
    std::transform(lower.begin(), lower.end(), lower.begin(),
                   [](unsigned char c)
                   { return static_cast<char>(std::tolower(c)); });

    if (lower == "hot" || lower == "repeated_hot_set" || lower == "repeated")
    {
        outType = WorkloadType::REPEATED_HOT_SET;
        return true;
    }
    if (lower == "scan" || lower == "sequential_scan" || lower == "sequential")
    {
        outType = WorkloadType::SEQUENTIAL_SCAN;
        return true;
    }
    if (lower == "changing" || lower == "changing_hot_set" || lower == "shift")
    {
        outType = WorkloadType::CHANGING_HOT_SET;
        return true;
    }
    return false;
}

std::string WorkloadGenerator::makeValue(size_t len, unsigned int index)
{
    if (len == 0)
    {
        return "";
    }
    static const char charset[] = "abcdefghijklmnopqrstuvwxyz0123456789";
    const size_t charsetSize = sizeof(charset) - 1;
    std::string out(len, 'a');
    unsigned int state = index + 1;
    for (size_t i = 0; i < len; ++i)
    {
        state = state * 1664525u + 1013904223u + static_cast<unsigned int>(i);
        out[i] = charset[(state >> 16) % charsetSize];
    }
    return out;
}

namespace
{
    // key number 0 is the hottest key, the last key is the coldest one
    size_t pickWeighted(std::mt19937 &rng, size_t n)
    {
        size_t total = n * (n + 1) / 2;
        size_t r = rng() % total;
        for (size_t i = 0; i < n; ++i)
        {
            size_t w = n - i;
            if (r < w)
            {
                return i;
            }
            r -= w;
        }
        return n - 1;
    }
}

std::vector<Request> WorkloadGenerator::generateRepeatedHotSet(const WorkloadConfig &config)
{
    std::vector<Request> reqs;
    reqs.reserve(config.count);

    // the hot set is a bit larger than the cache, so the policy matters
    size_t hotSize = config.cacheCapacity + 2;
    std::mt19937 rng(config.seed);

    while (reqs.size() < config.count)
    {
        size_t idx = pickWeighted(rng, hotSize);
        reqs.push_back(Request{Request::GET, "K" + std::to_string(idx), ""});
    }
    return reqs;
}

std::vector<Request> WorkloadGenerator::generateSequentialScan(const WorkloadConfig &config)
{
    std::vector<Request> reqs;
    reqs.reserve(config.count);

    std::mt19937 rng(config.seed);
    size_t hotSize = std::max<size_t>(1, config.cacheCapacity / 2);

    // phase 1: warm up the hot set
    size_t warmEnd = config.count / 4;
    while (reqs.size() < warmEnd)
    {
        reqs.push_back(Request{Request::GET, "H" + std::to_string(rng() % hotSize), ""});
    }

    // phase 2: every key is requested only once
    size_t scanEnd = warmEnd + config.count / 2;
    size_t scanCounter = 1;
    while (reqs.size() < scanEnd)
    {
        reqs.push_back(Request{Request::GET, "S" + std::to_string(scanCounter++), ""});
    }

    // phase 3: request the hot set again
    while (reqs.size() < config.count)
    {
        reqs.push_back(Request{Request::GET, "H" + std::to_string(rng() % hotSize), ""});
    }
    return reqs;
}

std::vector<Request> WorkloadGenerator::generateChangingHotSet(const WorkloadConfig &config)
{
    std::vector<Request> reqs;
    reqs.reserve(config.count);

    size_t setSize = config.cacheCapacity + 2;
    std::mt19937 rng(config.seed);
    size_t changeAt = config.count / 2;

    while (reqs.size() < config.count)
    {
        const char *prefix = (reqs.size() < changeAt) ? "A" : "B";
        size_t idx = pickWeighted(rng, setSize);
        reqs.push_back(Request{Request::GET, prefix + std::to_string(idx), ""});
    }
    return reqs;
}

std::vector<Request> WorkloadGenerator::generate(const WorkloadConfig &config)
{
    if (config.count == 0)
    {
        throw std::invalid_argument("Workload request count must be positive");
    }
    if (config.cacheCapacity == 0)
    {
        throw std::invalid_argument("Cache capacity must be positive");
    }

    switch (config.type)
    {
    case WorkloadType::REPEATED_HOT_SET:
        return generateRepeatedHotSet(config);
    case WorkloadType::SEQUENTIAL_SCAN:
        return generateSequentialScan(config);
    case WorkloadType::CHANGING_HOT_SET:
        return generateChangingHotSet(config);
    }
    throw std::invalid_argument("Unsupported workload type");
}