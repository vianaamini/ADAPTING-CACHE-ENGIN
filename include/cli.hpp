#pragma once

#include "adaptive.hpp"
#include "cache.hpp"
#include "common.hpp"
#include "runner.hpp"
#include "workload.hpp"
#include <cstddef>
#include <memory>
#include <string>
#include <vector>

class CliApp
{
public:
    CliApp(size_t windowSize = 100, size_t evaluationInterval = 25);
    int run();
    bool executeLine(const std::string &line);

private:
    std::unique_ptr<Cache> cache_;
    AdaptiveController controller_;
    bool adaptiveMode_ = false;
    Policy selectedPolicy_ = Policy::FIFO;
    unsigned int seed_ = 1;
    size_t valueLength_ = 5;
    size_t windowSize_;
    size_t evaluationInterval_;
    std::vector<Request> lastWorkload_;

    bool ensureCache(bool printError = true) const;
    void printSummary(const RunSummary &s) const;
    void handleCreate(const std::vector<std::string> &tokens);
    void handlePut(const std::vector<std::string> &tokens);
    void handleGet(const std::vector<std::string> &tokens);
    void handleRemove(const std::vector<std::string> &tokens);
    void handleDisplay(const std::vector<std::string> &tokens);
    void handleStats(const std::vector<std::string> &tokens);
    void handleMode(const std::vector<std::string> &tokens);
    void handleSeed(const std::vector<std::string> &tokens);
    void handleReplay(const std::vector<std::string> &tokens);
    void handleCompare(const std::vector<std::string> &tokens);
    void handleClear(const std::vector<std::string> &tokens);
    void handleSave(const std::vector<std::string> &tokens);
};