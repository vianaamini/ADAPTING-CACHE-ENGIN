#include "catch_amalgamated.hpp"
#include "cli.hpp"
#include "runner.hpp"
#include "workload.hpp"

#include <iostream>
#include <set>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

using namespace std;

static WorkloadConfig makeConfig(WorkloadType type, size_t count, size_t capacity, unsigned int seed = 1)
{
    WorkloadConfig cfg;
    cfg.type = type;
    cfg.count = count;
    cfg.cacheCapacity = capacity;
    cfg.seed = seed;
    return cfg;
}

static bool sameRequests(const vector<Request> &a, const vector<Request> &b)
{
    if (a.size() != b.size())
        return false;
    for (size_t i = 0; i < a.size(); ++i)
    {
        if (a[i].type != b[i].type || a[i].key != b[i].key || a[i].value != b[i].value)
            return false;
    }
    return true;
}

static vector<Request> makeGetRequests(const vector<string> &keys)
{
    vector<Request> reqs;
    for (const string &k : keys)
        reqs.push_back(Request{Request::GET, k, ""});
    return reqs;
}

static string run(CliApp &app, const string &line)
{
    ostringstream buffer;
    streambuf *old = cout.rdbuf(buffer.rdbuf());
    app.executeLine(line);
    cout.rdbuf(old);
    return buffer.str();
}

TEST_CASE("workload: same seed gives the same requests, another seed does not")
{
    for (WorkloadType t : {WorkloadType::REPEATED_HOT_SET, WorkloadType::CHANGING_HOT_SET})
    {
        auto a = WorkloadGenerator::generate(makeConfig(t, 300, 4, 7));
        auto b = WorkloadGenerator::generate(makeConfig(t, 300, 4, 7));
        auto c = WorkloadGenerator::generate(makeConfig(t, 300, 4, 8));
        CHECK(sameRequests(a, b));
        CHECK_FALSE(sameRequests(a, c));
    }
}

TEST_CASE("workload: every type returns exactly count GET requests")
{
    for (WorkloadType t : {WorkloadType::REPEATED_HOT_SET, WorkloadType::SEQUENTIAL_SCAN, WorkloadType::CHANGING_HOT_SET})
    {
        auto reqs = WorkloadGenerator::generate(makeConfig(t, 123, 5));
        REQUIRE(reqs.size() == 123);
        for (const Request &r : reqs)
            CHECK(r.type == Request::GET);
    }
}

TEST_CASE("workload: repeated hot set is a little larger than the cache")
{
    auto reqs = WorkloadGenerator::generate(makeConfig(WorkloadType::REPEATED_HOT_SET, 2000, 8));
    set<string> keys;
    for (const Request &r : reqs)
        keys.insert(r.key);
    CHECK(keys.size() == 10);
}

TEST_CASE("workload: sequential scan has warm-up, one-time keys, then the hot set again")
{
    const size_t capacity = 4;
    auto reqs = WorkloadGenerator::generate(makeConfig(WorkloadType::SEQUENTIAL_SCAN, 100, capacity));
    REQUIRE(reqs.size() == 100);

    set<string> scanKeys;
    for (size_t i = 0; i < 100; ++i)
    {
        bool hot = reqs[i].key[0] == 'H';
        if (i < 25 || i >= 75)
            CHECK(hot);
        else
        {
            CHECK_FALSE(hot);
            scanKeys.insert(reqs[i].key);
        }
    }
    CHECK(scanKeys.size() == 50);
    CHECK(scanKeys.size() > capacity);
}

TEST_CASE("workload: changing hot set switches to a different key set")
{
    auto reqs = WorkloadGenerator::generate(makeConfig(WorkloadType::CHANGING_HOT_SET, 200, 4));
    for (size_t i = 0; i < 200; ++i)
        CHECK(reqs[i].key[0] == (i < 100 ? 'A' : 'B'));
}

TEST_CASE("workload: invalid configuration is rejected")
{
    REQUIRE_THROWS_AS(WorkloadGenerator::generate(makeConfig(WorkloadType::REPEATED_HOT_SET, 0, 4)), invalid_argument);
    REQUIRE_THROWS_AS(WorkloadGenerator::generate(makeConfig(WorkloadType::REPEATED_HOT_SET, 10, 0)), invalid_argument);
}

TEST_CASE("workload: parseType understands the short names")
{
    WorkloadType t;
    REQUIRE(WorkloadGenerator::parseType("HOT", t));
    CHECK(t == WorkloadType::REPEATED_HOT_SET);
    REQUIRE(WorkloadGenerator::parseType("scan", t));
    CHECK(t == WorkloadType::SEQUENTIAL_SCAN);
    REQUIRE(WorkloadGenerator::parseType("changing", t));
    CHECK(t == WorkloadType::CHANGING_HOT_SET);
    CHECK_FALSE(WorkloadGenerator::parseType("nothing", t));
}

TEST_CASE("runner: a missed GET loads the key into the cache")
{
    auto s = WorkloadRunner::replayRequests(makeGetRequests({"A", "A"}), 2, Policy::FIFO, false);
    CHECK(s.stats.hits == 1);
    CHECK(s.stats.misses == 1);
    CHECK(s.hasHitRate);
    CHECK(s.hitRate == Catch::Approx(50.0));
}

TEST_CASE("runner: FIFO and LRU give different results on A B C A D B")
{
    auto reqs = makeGetRequests({"A", "B", "C", "A", "D", "B"});
    auto fifo = WorkloadRunner::replayRequests(reqs, 3, Policy::FIFO, false);
    auto lru = WorkloadRunner::replayRequests(reqs, 3, Policy::LRU, false);

    CHECK(fifo.stats.hits == 2);
    CHECK(fifo.stats.evictions == 1);
    CHECK(lru.stats.hits == 1);
    CHECK(lru.stats.evictions == 2);
}

TEST_CASE("runner: PUT and REMOVE are not counted as GET")
{
    vector<Request> reqs = {
        Request{Request::PUT, "A", "1"},
        Request{Request::GET, "A", ""},
        Request{Request::REMOVE, "A", ""},
        Request{Request::GET, "A", ""}};
    auto s = WorkloadRunner::replayRequests(reqs, 2, Policy::LRU, false);

    CHECK(s.totalRequests == 4);
    CHECK(s.getRequests == 2);
    CHECK(s.stats.hits == 1);
    CHECK(s.stats.misses == 1);
}

TEST_CASE("runner: no GET means the hit rate is N/A")
{
    vector<Request> reqs = {Request{Request::PUT, "A", "1"}};
    auto s = WorkloadRunner::replayRequests(reqs, 2, Policy::FIFO, false);
    CHECK_FALSE(s.hasHitRate);
}

TEST_CASE("runner: zero capacity is rejected")
{
    REQUIRE_THROWS_AS(WorkloadRunner::replayRequests(makeGetRequests({"A"}), 0, Policy::FIFO, false), invalid_argument);
    REQUIRE_THROWS_AS(WorkloadRunner::compareRequests(makeGetRequests({"A"}), 0), invalid_argument);
}

TEST_CASE("runner: adaptive replay counts evaluations")
{
    auto reqs = WorkloadGenerator::generate(makeConfig(WorkloadType::REPEATED_HOT_SET, 1000, 8));
    auto s = WorkloadRunner::replayRequests(reqs, 8, Policy::FIFO, true, 100, 25);

    CHECK(s.modeLabel == "ADAPTIVE");
    CHECK(s.evaluations == (1000 - 100) / 25 + 1);
}

TEST_CASE("runner: compare runs the same workload on all three modes and is repeatable")
{
    auto reqs = WorkloadGenerator::generate(makeConfig(WorkloadType::REPEATED_HOT_SET, 1000, 8, 3));
    auto a = WorkloadRunner::compareRequests(reqs, 8);
    auto b = WorkloadRunner::compareRequests(reqs, 8);

    CHECK(a.fifo.modeLabel == "FIFO");
    CHECK(a.lru.modeLabel == "LRU");
    CHECK(a.adaptive.modeLabel == "ADAPTIVE");
    CHECK(a.fifo.getRequests == 1000);
    CHECK(a.lru.stats.hits >= a.fifo.stats.hits);
    CHECK(a.fifo.stats.hits == b.fifo.stats.hits);
    CHECK(a.lru.stats.hits == b.lru.stats.hits);
    CHECK(a.adaptive.stats.hits == b.adaptive.stats.hits);
}

TEST_CASE("cli: CREATE rejects zero, negative and non-numeric capacity")
{
    CliApp app;
    for (string bad : {"CREATE 0", "CREATE -5", "CREATE abc", "CREATE 3.5", "CREATE", "CREATE 18446744073709551615"})
        CHECK(run(app, bad).find("Error") == 0);
    CHECK(run(app, "CREATE 3").find("OK") == 0);
}

TEST_CASE("cli: commands need a cache first")
{
    CliApp app;
    for (string cmd : {"PUT A 1", "GET A", "REMOVE A", "DISPLAY", "STATS", "CLEAR"})
        CHECK(run(app, cmd).find("CREATE") != string::npos);
}

TEST_CASE("cli: GET, REMOVE and STATS messages")
{
    CliApp app;
    run(app, "CREATE 2");
    CHECK(run(app, "STATS").find("Hit Rate: N/A") != string::npos);
    run(app, "PUT A 1");
    CHECK(run(app, "GET A").find("HIT: 1") == 0);
    CHECK(run(app, "GET Z").find("MISS") == 0);
    CHECK(run(app, "REMOVE Z").find("NOT PRESENT") == 0);
    CHECK(run(app, "REMOVE A").find("OK") == 0);
    CHECK(run(app, "STATS").find("Hit Rate: 50.00%") != string::npos);
}

TEST_CASE("cli: MODE chosen before CREATE is kept")
{
    CliApp app;
    run(app, "MODE LRU");
    run(app, "CREATE 3");
    CHECK(run(app, "STATS").find("Mode: LRU") == 0);
}

TEST_CASE("cli: unknown command, bad MODE and bad SEED")
{
    CliApp app;
    CHECK(run(app, "HELLO").find("unknown command") != string::npos);
    CHECK(run(app, "MODE SLOW").find("Error") == 0);
    CHECK(run(app, "SEED abc").find("Error") == 0);
    CHECK(run(app, "SEED -1").find("Error") == 0);
    CHECK(run(app, "SEED 5").find("OK") == 0);
}

TEST_CASE("cli: the same SEED gives the same COMPARE output")
{
    CliApp app;
    run(app, "CREATE 6");
    run(app, "SEED 11");
    string first = run(app, "COMPARE hot 500");
    run(app, "SEED 11");
    string second = run(app, "COMPARE hot 500");
    run(app, "SEED 12");
    string third = run(app, "COMPARE hot 500");

    CHECK(first == second);
    CHECK(first != third);
}

TEST_CASE("cli: EXIT stops the program")
{
    CliApp app;
    CHECK_FALSE(app.executeLine("EXIT"));
    CHECK(run(app, "CREATE 2").find("OK") == 0);
}
