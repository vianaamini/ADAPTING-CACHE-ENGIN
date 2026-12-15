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

std::vector<Request> WorkloadGenerator::generateRepeatedHotSet(const WorkloadConfig &config)
{
    std::vector<Request> reqs;
    reqs.reserve(config.count);

    std::vector<std::string> hotKeys = {"A", "B", "C", "D"};
    for (size_t i = 0; i < hotKeys.size() && reqs.size() < config.count; ++i)
    {
        reqs.push_back(Request{Request::PUT, hotKeys[i], makeValue(config.valueLength, static_cast<unsigned int>(i))});
    }

    std::mt19937 rng(config.seed);
    std::discrete_distribution<size_t> dist({40.0, 30.0, 20.0, 10.0});

    while (reqs.size() < config.count)
    {
        size_t idx = dist(rng);
        reqs.push_back(Request{Request::GET, hotKeys[idx], ""});
    }

    return reqs;
}

std::vector<Request> WorkloadGenerator::generateSequentialScan(const WorkloadConfig &config)
{
    std::vector<Request> reqs;
    reqs.reserve(config.count);

    std::mt19937 rng(config.seed);
    size_t hotSize = std::max<size_t>(1, std::min<size_t>(3, config.cacheCapacity > 1 ? config.cacheCapacity - 1 : 1));
    std::vector<std::string> hotKeys;
    for (size_t i = 0; i < hotSize && reqs.size() < config.count; ++i)
    {
        std::string k = "H" + std::to_string(i);
        hotKeys.push_back(k);
        reqs.push_back(Request{Request::PUT, k, makeValue(config.valueLength, static_cast<unsigned int>(i))});
    }

    size_t warmupGets = std::min<size_t>(config.count / 6, hotKeys.size() * 3);
    for (size_t i = 0; i < warmupGets && reqs.size() < config.count; ++i)
    {
        reqs.push_back(Request{Request::GET, hotKeys[rng() % hotKeys.size()], ""});
    }

    size_t scanTotal = std::max<size_t>(config.cacheCapacity + 2, (config.count * 2) / 3);
    size_t scanCounter = 1;
    for (size_t i = 0; i < scanTotal && reqs.size() < config.count; ++i)
    {
        std::string scanKey = "S_" + std::to_string(config.seed) + "_" + std::to_string(scanCounter++);
        reqs.push_back(Request{Request::PUT, scanKey, makeValue(config.valueLength, static_cast<unsigned int>(scanCounter))});
        if (reqs.size() < config.count)
        {
            reqs.push_back(Request{Request::GET, scanKey, ""});
        }
    }

    while (reqs.size() < config.count)
    {
        reqs.push_back(Request{Request::GET, hotKeys[rng() % hotKeys.size()], ""});
    }

    return reqs;
}

std::vector<Request> WorkloadGenerator::generateChangingHotSet(const WorkloadConfig &config)
{
    std::vector<Request> reqs;
    reqs.reserve(config.count);

    std::vector<std::string> set1 = {"A", "B", "C", "D"};
    std::vector<std::string> set2 = {"W", "X", "Y", "Z"};

    for (size_t i = 0; i < set1.size() && reqs.size() < config.count; ++i)
    {
        reqs.push_back(Request{Request::PUT, set1[i], makeValue(config.valueLength, static_cast<unsigned int>(i))});
    }
    for (size_t i = 0; i < set2.size() && reqs.size() < config.count; ++i)
    {
        reqs.push_back(Request{Request::PUT, set2[i], makeValue(config.valueLength, static_cast<unsigned int>(i + 10))});
    }

    std::mt19937 rng(config.seed);
    size_t phase1End = config.count / 3;
    size_t phase2End = (2 * config.count) / 3;

    while (reqs.size() < config.count)
    {
        size_t pos = reqs.size();
        const auto &activeSet = (pos < phase1End) ? set1 : (pos < phase2End ? set2 : set1);
        size_t idx = rng() % activeSet.size();
        reqs.push_back(Request{Request::GET, activeSet[idx], ""});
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