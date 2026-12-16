#include "cli.hpp"
#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <memory>
#include <sstream>
#include <stdexcept>

namespace
{

    std::string toUpper(std::string s)
    {
        std::transform(s.begin(), s.end(), s.begin(),
                       [](unsigned char c)
                       { return static_cast<char>(std::toupper(c)); });
        return s;
    }

    std::vector<std::string> tokenize(const std::string &line)
    {
        std::istringstream iss(line);
        std::vector<std::string> tokens;
        std::string tok;
        while (iss >> tok)
        {
            tokens.push_back(tok);
        }
        return tokens;
    }

    bool parsePositiveSize(const std::string &str, size_t &out)
    {
        if (str.empty())
            return false;
        for (unsigned char c : str)
        {
            if (!std::isdigit(c))
                return false;
        }
        try
        {
            unsigned long long val = std::stoull(str);
            if (val == 0)
                return false;
            out = static_cast<size_t>(val);
            return true;
        }
        catch (...)
        {
            return false;
        }
    }

    bool parseUnsignedInt(const std::string &str, unsigned int &out)
    {
        if (str.empty())
            return false;
        for (unsigned char c : str)
        {
            if (!std::isdigit(c))
                return false;
        }
        try
        {
            unsigned long long val = std::stoull(str);
            if (val > 4294967295ULL)
                return false;
            out = static_cast<unsigned int>(val);
            return true;
        }
        catch (...)
        {
            return false;
        }
    }

    bool loadRequestsFromFile(const std::string &path, std::vector<Request> &outRequests, std::string &errMsg)
    {
        std::ifstream in(path);
        if (!in.is_open())
        {
            errMsg = "Error: cannot open workload file '" + path + "'";
            return false;
        }

        std::vector<Request> reqs;
        std::string line;
        size_t lineNum = 0;

        while (std::getline(in, line))
        {
            lineNum++;
            std::vector<std::string> parts = tokenize(line);
            if (parts.empty() || parts[0][0] == '#')
            {
                continue;
            }

            std::string op = toUpper(parts[0]);
            if (op == "PUT")
            {
                if (parts.size() < 3)
                {
                    errMsg = "Error at line " + std::to_string(lineNum) + ": PUT requires <key> <value>";
                    return false;
                }
                reqs.push_back(Request{Request::PUT, parts[1], parts[2]});
            }
            else if (op == "GET")
            {
                if (parts.size() < 2)
                {
                    errMsg = "Error at line " + std::to_string(lineNum) + ": GET requires <key>";
                    return false;
                }
                reqs.push_back(Request{Request::GET, parts[1], ""});
            }
            else if (op == "REMOVE")
            {
                if (parts.size() < 2)
                {
                    errMsg = "Error at line " + std::to_string(lineNum) + ": REMOVE requires <key>";
                    return false;
                }
                reqs.push_back(Request{Request::REMOVE, parts[1], ""});
            }
            else
            {
                errMsg = "Error at line " + std::to_string(lineNum) + ": unknown operation '" + parts[0] + "'";
                return false;
            }
        }

        if (reqs.empty())
        {
            errMsg = "Error: workload file '" + path + "' contains no valid requests";
            return false;
        }

        outRequests = std::move(reqs);
        return true;
    }

}

CliApp::CliApp(size_t windowSize, size_t evaluationInterval)
    : controller_(windowSize, evaluationInterval),
      windowSize_(windowSize),
      evaluationInterval_(evaluationInterval) {}

bool CliApp::ensureCache(bool printError) const
{
    if (!cache_)
    {
        if (printError)
        {
            std::cout << "Error: cache is not initialized. Run CREATE <capacity> first.\n";
        }
        return false;
    }
    return true;
}

void CliApp::printSummary(const RunSummary &s) const
{
    std::cout << "  [" << s.modeLabel << "] "
              << "Requests=" << s.totalRequests
              << " (GETs=" << s.getRequests << ")"
              << " | Hits=" << s.stats.hits
              << " | Misses=" << s.stats.misses
              << " | HitRate=";
    if (s.hasHitRate)
    {
        std::cout << std::fixed << std::setprecision(2) << s.hitRate << "%";
    }
    else
    {
        std::cout << "N/A";
    }
    std::cout << " | Evictions=" << s.stats.evictions;
    if (s.modeLabel == "ADAPTIVE")
    {
        std::cout << " | Evaluations=" << s.evaluations
                  << " | Switches=" << s.policyChanges;
    }
    std::cout << "\n";
}

void CliApp::handleCreate(const std::vector<std::string> &tokens)
{
    if (tokens.size() != 2)
    {
        std::cout << "Error: usage is CREATE <positive_capacity>\n";
        return;
    }
    size_t cap = 0;
    if (!parsePositiveSize(tokens[1], cap) || cap > 1000000000ULL)
    {
        std::cout << "Error: capacity must be a positive integer (> 0).\n";
        return;
    }

    try
    {
        cache_ = std::make_unique<Cache>(static_cast<long long>(cap), selectedPolicy_);
    }
    catch (const std::exception &ex)
    {
        std::cout << "Error: " << ex.what() << "\n";
        return;
    }
    controller_.reset();
    std::cout << "OK: cache created with capacity " << cap << ".\n";
}

void CliApp::handlePut(const std::vector<std::string> &tokens)
{
    if (!ensureCache())
        return;
    if (tokens.size() < 3)
    {
        std::cout << "Error: usage is PUT <key> <value>\n";
        return;
    }
    std::string value = tokens[2];
    for (size_t i = 3; i < tokens.size(); ++i)
    {
        value += " " + tokens[i];
    }
    cache_->put(tokens[1], value);
    std::cout << "OK\n";
}

void CliApp::handleGet(const std::vector<std::string> &tokens)
{
    if (!ensureCache())
        return;
    if (tokens.size() != 2)
    {
        std::cout << "Error: usage is GET <key>\n";
        return;
    }
    auto val = cache_->get(tokens[1]);
    if (adaptiveMode_)
    {
        controller_.onGet(tokens[1], *cache_);
    }
    if (val.has_value())
    {
        std::cout << "HIT: " << *val << "\n";
    }
    else
    {
        std::cout << "MISS: key '" << tokens[1] << "' not found.\n";
    }
}

void CliApp::handleRemove(const std::vector<std::string> &tokens)
{
    if (!ensureCache())
        return;
    if (tokens.size() != 2)
    {
        std::cout << "Error: usage is REMOVE <key>\n";
        return;
    }
    if (cache_->remove(tokens[1]))
    {
        std::cout << "OK: removed '" << tokens[1] << "'.\n";
    }
    else
    {
        std::cout << "NOT PRESENT: key '" << tokens[1] << "' not found (no change).\n";
    }
}

void CliApp::handleDisplay(const std::vector<std::string> &tokens)
{
    if (!ensureCache())
        return;
    if (tokens.size() != 1)
    {
        std::cout << "Error: usage is DISPLAY\n";
        return;
    }

    if (adaptiveMode_)
    {
        std::cout << "[ADAPTIVE - active policy: "
                  << (cache_->policy() == Policy::FIFO ? "FIFO" : "LRU") << "]\n";
    }
    else if (cache_->policy() == Policy::FIFO)
    {
        std::cout << "[FIFO] oldest inserted -> newest inserted\n";
    }
    else
    {
        std::cout << "[LRU] least recently used -> most recently used\n";
    }

    auto items = cache_->entries();
    if (items.empty())
    {
        std::cout << "(empty)\n";
    }
    else
    {
        for (size_t i = 0; i < items.size(); ++i)
        {
            if (i > 0)
                std::cout << ", ";
            std::cout << items[i].first << "=" << items[i].second;
        }
        std::cout << "\n";
    }
    std::cout << "Size: " << cache_->size() << "/" << cache_->capacity() << "\n";
}

void CliApp::handleStats(const std::vector<std::string> &tokens)
{
    if (!ensureCache())
        return;
    if (tokens.size() != 1)
    {
        std::cout << "Error: usage is STATS\n";
        return;
    }

    Stats st = cache_->stats();
    size_t totalGets = st.hits + st.misses;

    std::cout << "Mode: " << (adaptiveMode_ ? "ADAPTIVE" : (cache_->policy() == Policy::FIFO ? "FIFO" : "LRU"));
    if (adaptiveMode_)
    {
        std::cout << " (Active: " << (cache_->policy() == Policy::FIFO ? "FIFO" : "LRU") << ")";
    }
    std::cout << "\n";
    std::cout << "Capacity: " << cache_->capacity() << "\n";
    std::cout << "Size: " << cache_->size() << "\n";
    std::cout << "Hits: " << st.hits << "\n";
    std::cout << "Misses: " << st.misses << "\n";

    if (totalGets == 0)
    {
        std::cout << "Hit Rate: N/A\n";
    }
    else
    {
        double rate = (static_cast<double>(st.hits) / static_cast<double>(totalGets)) * 100.0;
        std::cout << "Hit Rate: " << std::fixed << std::setprecision(2) << rate << "%\n";
    }

    std::cout << "Evictions: " << st.evictions << "\n";
    if (adaptiveMode_)
    {
        std::cout << "Policy Switches: " << controller_.getPolicyChanges() << "\n";
        std::cout << "Evaluations: " << controller_.getEvaluations() << "\n";
    }
}

void CliApp::handleMode(const std::vector<std::string> &tokens)
{
    if (tokens.size() != 2)
    {
        std::cout << "Error: usage is MODE <FIFO|LRU|ADAPTIVE>\n";
        return;
    }
    std::string m = toUpper(tokens[1]);
    if (m == "FIFO")
    {
        adaptiveMode_ = false;
        selectedPolicy_ = Policy::FIFO;
        if (cache_)
            cache_->setPolicy(Policy::FIFO);
        std::cout << "OK: mode set to FIFO.\n";
    }
    else if (m == "LRU")
    {
        adaptiveMode_ = false;
        selectedPolicy_ = Policy::LRU;
        if (cache_)
            cache_->setPolicy(Policy::LRU);
        std::cout << "OK: mode set to LRU.\n";
    }
    else if (m == "ADAPTIVE")
    {
        adaptiveMode_ = true;
        selectedPolicy_ = Policy::FIFO;
        controller_.reset();
        if (cache_)
            cache_->setPolicy(Policy::FIFO);
        std::cout << "OK: mode set to ADAPTIVE (starting with FIFO).\n";
    }
    else
    {
        std::cout << "Error: unknown mode '" << tokens[1] << "'. Use FIFO, LRU, or ADAPTIVE.\n";
    }
}

void CliApp::handleSeed(const std::vector<std::string> &tokens)
{
    if (tokens.size() != 2)
    {
        std::cout << "Error: usage is SEED <number>\n";
        return;
    }
    unsigned int newSeed = 0;
    if (!parseUnsignedInt(tokens[1], newSeed))
    {
        std::cout << "Error: seed must be a non-negative integer.\n";
        return;
    }
    seed_ = newSeed;
    std::cout << "OK: seed set to " << seed_ << ".\n";
}

void CliApp::handleReplay(const std::vector<std::string> &tokens)
{
    if (!ensureCache())
        return;

    std::vector<Request> reqs;
    std::string label;

    if (tokens.size() == 1)
    {
        if (lastWorkload_.empty())
        {
            std::cout << "Error: no workload generated or specified yet. Use REPLAY <hot|scan|changing> [count] or REPLAY <file>.\n";
            return;
        }
        reqs = lastWorkload_;
        label = "last workload";
    }
    else if (tokens.size() == 2 || tokens.size() == 3)
    {
        WorkloadType wType;
        if (WorkloadGenerator::parseType(tokens[1], wType))
        {
            size_t count = 1000;
            if (tokens.size() == 3 && !parsePositiveSize(tokens[2], count))
            {
                std::cout << "Error: request count must be a positive integer (> 0).\n";
                return;
            }
            WorkloadConfig cfg;
            cfg.type = wType;
            cfg.count = count;
            cfg.cacheCapacity = cache_->capacity();
            cfg.seed = seed_;
            cfg.valueLength = valueLength_;
            try
            {
                reqs = WorkloadGenerator::generate(cfg);
            }
            catch (const std::exception &ex)
            {
                std::cout << "Error: " << ex.what() << "\n";
                return;
            }
            lastWorkload_ = reqs;
            label = WorkloadGenerator::typeToString(wType);
        }
        else
        {
            if (tokens.size() != 2)
            {
                std::cout << "Error: unexpected extra argument for file replay.\n";
                return;
            }
            std::string err;
            if (!loadRequestsFromFile(tokens[1], reqs, err))
            {
                std::cout << err << "\n";
                return;
            }
            lastWorkload_ = reqs;
            label = tokens[1];
        }
    }
    else
    {
        std::cout << "Error: usage is REPLAY <hot|scan|changing> [count] or REPLAY <file_path>\n";
        return;
    }

    RunSummary res = WorkloadRunner::replayRequests(
        reqs,
        cache_->capacity(),
        adaptiveMode_ ? Policy::FIFO : cache_->policy(),
        adaptiveMode_,
        windowSize_,
        evaluationInterval_,
        false);

    std::cout << "Replay completed (" << label << "):\n";
    printSummary(res);
}

void CliApp::handleCompare(const std::vector<std::string> &tokens)
{
    size_t cap = cache_ ? cache_->capacity() : 0;
    std::vector<Request> reqs;
    std::string label;

    if (tokens.size() == 1)
    {
        if (lastWorkload_.empty())
        {
            std::cout << "Error: no workload specified. Use COMPARE <hot|scan|changing> [count] [capacity] or COMPARE <file> [capacity].\n";
            return;
        }
        if (cap == 0)
        {
            std::cout << "Error: cache capacity is not set. Run CREATE <capacity> first or pass capacity.\n";
            return;
        }
        reqs = lastWorkload_;
        label = "last workload";
    }
    else if (tokens.size() == 2 || tokens.size() == 3 || tokens.size() == 4)
    {
        WorkloadType wType;
        if (WorkloadGenerator::parseType(tokens[1], wType))
        {
            size_t count = 1000;
            if (tokens.size() >= 3 && !parsePositiveSize(tokens[2], count))
            {
                std::cout << "Error: request count must be a positive integer (> 0).\n";
                return;
            }
            if (tokens.size() == 4 && !parsePositiveSize(tokens[3], cap))
            {
                std::cout << "Error: capacity must be a positive integer (> 0).\n";
                return;
            }
            if (cap == 0)
            {
                std::cout << "Error: capacity must be positive. Run CREATE <capacity> or pass capacity.\n";
                return;
            }
            WorkloadConfig cfg;
            cfg.type = wType;
            cfg.count = count;
            cfg.cacheCapacity = cap;
            cfg.seed = seed_;
            cfg.valueLength = valueLength_;
            try
            {
                reqs = WorkloadGenerator::generate(cfg);
            }
            catch (const std::exception &ex)
            {
                std::cout << "Error: " << ex.what() << "\n";
                return;
            }
            lastWorkload_ = reqs;
            label = WorkloadGenerator::typeToString(wType);
        }
        else
        {
            if (tokens.size() == 3)
            {
                if (!parsePositiveSize(tokens[2], cap))
                {
                    std::cout << "Error: capacity must be a positive integer (> 0).\n";
                    return;
                }
            }
            else if (tokens.size() > 3)
            {
                std::cout << "Error: usage is COMPARE <file_path> [capacity]\n";
                return;
            }
            if (cap == 0)
            {
                std::cout << "Error: capacity must be positive. Run CREATE <capacity> or pass capacity.\n";
                return;
            }
            std::string err;
            if (!loadRequestsFromFile(tokens[1], reqs, err))
            {
                std::cout << err << "\n";
                return;
            }
            lastWorkload_ = reqs;
            label = tokens[1];
        }
    }
    else
    {
        std::cout << "Error: invalid arguments for COMPARE.\n";
        return;
    }

    CompareResult cmp = WorkloadRunner::compareRequests(reqs, cap, windowSize_, evaluationInterval_);
    std::cout << "Comparison on workload '" << label << "' (capacity=" << cap << ", seed=" << seed_ << "):\n";
    printSummary(cmp.fifo);
    printSummary(cmp.lru);
    printSummary(cmp.adaptive);
}

void CliApp::handleSave(const std::vector<std::string> &tokens)
{
    if (tokens.size() != 2)
    {
        std::cout << "Error: usage is SAVE <file_path>\n";
        return;
    }
    if (lastWorkload_.empty())
    {
        std::cout << "Error: no workload to save. Run REPLAY or COMPARE first.\n";
        return;
    }
    std::ofstream out(tokens[1]);
    if (!out.is_open())
    {
        std::cout << "Error: cannot write to '" << tokens[1] << "'.\n";
        return;
    }
    for (const Request &r : lastWorkload_)
    {
        if (r.type == Request::PUT)
            out << "PUT " << r.key << " " << r.value << "\n";
        else if (r.type == Request::GET)
            out << "GET " << r.key << "\n";
        else
            out << "REMOVE " << r.key << "\n";
    }
    std::cout << "OK: saved " << lastWorkload_.size() << " requests to '" << tokens[1] << "'.\n";
}

void CliApp::handleClear(const std::vector<std::string> &tokens)
{
    if (!ensureCache())
        return;
    if (tokens.size() != 1)
    {
        std::cout << "Error: usage is CLEAR\n";
        return;
    }
    cache_->clear();
    controller_.reset();
    std::cout << "OK: cache cleared.\n";
}

bool CliApp::executeLine(const std::string &line)
{
    std::vector<std::string> tokens = tokenize(line);
    if (tokens.empty())
    {
        return true;
    }

    std::string cmd = toUpper(tokens[0]);
    try
    {
    if (cmd == "EXIT" || cmd == "QUIT")
    {
        if (tokens.size() != 1)
        {
            std::cout << "Error: usage is EXIT\n";
            return true;
        }
        return false;
    }
    else if (cmd == "CREATE")
    {
        handleCreate(tokens);
    }
    else if (cmd == "PUT")
    {
        handlePut(tokens);
    }
    else if (cmd == "GET")
    {
        handleGet(tokens);
    }
    else if (cmd == "REMOVE")
    {
        handleRemove(tokens);
    }
    else if (cmd == "DISPLAY")
    {
        handleDisplay(tokens);
    }
    else if (cmd == "STATS")
    {
        handleStats(tokens);
    }
    else if (cmd == "MODE")
    {
        handleMode(tokens);
    }
    else if (cmd == "SEED")
    {
        handleSeed(tokens);
    }
    else if (cmd == "REPLAY")
    {
        handleReplay(tokens);
    }
    else if (cmd == "COMPARE")
    {
        handleCompare(tokens);
    }
    else if (cmd == "CLEAR")
    {
        handleClear(tokens);
    }
    else if (cmd == "SAVE")
    {
        handleSave(tokens);
    }
    else
    {
        std::cout << "Error: unknown command '" << tokens[0] << "'.\n";
    }
    }
    catch (const std::exception &ex)
    {
        std::cout << "Error: " << ex.what() << "\n";
    }
    return true;
}

int CliApp::run()
{
    std::string line;
    while (true)
    {
        std::cout << "cache> " << std::flush;
        if (!std::getline(std::cin, line))
        {
            break;
        }
        if (!executeLine(line))
        {
            break;
        }
    }
    return 0;
}