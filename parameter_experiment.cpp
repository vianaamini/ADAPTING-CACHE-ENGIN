
#include "runner.hpp"
#include "workload.hpp"
#include <iostream>
#include <vector>

using namespace std;

void runExperiment(WorkloadType type, size_t W, size_t E,
                   const string& name)
{
    WorkloadConfig cfg;
    cfg.type = type;
    cfg.count = 2000;
    cfg.cacheCapacity = 8;
    cfg.seed = 1;

    auto requests = WorkloadGenerator::generate(cfg);

    auto result = WorkloadRunner::replayRequests(
        requests, 8, Policy::FIFO, true, W, E, false
    );

    cout << name
         << " | W=" << W
         << " E=" << E
         << " | Hits=" << result.stats.hits
         << " | Misses=" << result.stats.misses
         << " | Evictions=" << result.stats.evictions
         << " | HitRate=" << result.hitRate
         << "% | Evaluations=" << result.evaluations
         << " | Switches=" << result.policyChanges
         << '\n';
}

int main()
{
    cout << "=== SECTION 6.4 ===\n";

    runExperiment(WorkloadType::REPEATED_HOT_SET, 100, 25, "Hot");
    runExperiment(WorkloadType::SEQUENTIAL_SCAN, 100, 25, "Scan");
    runExperiment(WorkloadType::CHANGING_HOT_SET, 100, 25, "Changing");

    cout << "\n=== SECTION 7.3 ===\n";

    runExperiment(WorkloadType::CHANGING_HOT_SET, 20, 5, "Changing");
    runExperiment(WorkloadType::CHANGING_HOT_SET, 100, 25, "Changing");
    runExperiment(WorkloadType::CHANGING_HOT_SET, 100, 100, "Changing");
    runExperiment(WorkloadType::CHANGING_HOT_SET, 300, 25, "Changing");

    return 0;
}
