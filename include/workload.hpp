#pragma once

#include "common.hpp"
#include <cstddef>
#include <string>
#include <vector>

enum class WorkloadType
{
    REPEATED_HOT_SET,
    SEQUENTIAL_SCAN,
    CHANGING_HOT_SET
};

struct WorkloadConfig
{
    WorkloadType type = WorkloadType::REPEATED_HOT_SET;
    size_t count = 100;
    size_t cacheCapacity = 4;
    unsigned int seed = 1;
    size_t valueLength = 5;
};

class WorkloadGenerator
{
public:
    static std::vector<Request> generate(const WorkloadConfig &config);
    static std::string typeToString(WorkloadType type);
    static bool parseType(const std::string &name, WorkloadType &outType);

private:
    static std::string makeValue(size_t len, unsigned int index);
    static std::vector<Request> generateRepeatedHotSet(const WorkloadConfig &config);
    static std::vector<Request> generateSequentialScan(const WorkloadConfig &config);
    static std::vector<Request> generateChangingHotSet(const WorkloadConfig &config);
};