#include "catch_amalgamated.hpp"
#include "cache.hpp"
#include "dll.hpp"
#include <string>
#include <stdexcept>
using namespace std;
static string keys(const Cache& c) {
    string result;
    for (const auto& item : c.entries()) result += item.first;
    return result;
}

static void fillABC(Cache& c) {
    c.put("A", "1");
    c.put("B", "2");
    c.put("C", "3");
}

TEST_CASE("put and get count hits and misses") {
    Cache c(3, Policy::FIFO);
    c.put("A", "1");

    REQUIRE(c.get("A") == string("1"));
    REQUIRE_FALSE(c.get("Z").has_value());
    CHECK(c.stats().hits == 1);
    CHECK(c.stats().misses == 1);
}

TEST_CASE("updating a key does not add a new entry") {
    Cache c(3, Policy::FIFO);
    c.put("A", "1");
    c.put("A", "9");

    CHECK(c.size() == 1);
    CHECK(c.get("A") == string("9"));
}

TEST_CASE("FIFO evicts the first inserted key") {
    Cache c(3, Policy::FIFO);
    fillABC(c);
    c.get("A");
    c.put("D", "4");

    CHECK(keys(c) == "BCD");
    CHECK(c.stats().evictions == 1);
}

TEST_CASE("LRU evicts the least recently used key") {
    Cache c(3, Policy::LRU);
    fillABC(c);
    c.get("A");
    c.put("D", "4");

    CHECK(keys(c) == "CAD");
    CHECK(c.stats().evictions == 1);
}

TEST_CASE("update keeps FIFO position but refreshes LRU position") {
    Cache fifo(3, Policy::FIFO);
    Cache lru(3, Policy::LRU);
    fillABC(fifo);
    fillABC(lru);
    fifo.put("A", "9");
    lru.put("A", "9");

    CHECK(keys(fifo) == "ABC");
    CHECK(keys(lru) == "BCA");
}

TEST_CASE("a miss does not change the order") {
    Cache c(3, Policy::LRU);
    fillABC(c);
    c.get("Z");

    CHECK(keys(c) == "ABC");
}

TEST_CASE("remove") {
    Cache c(3, Policy::FIFO);
    fillABC(c);

    SECTION("existing key") {
        REQUIRE(c.remove("B"));
        CHECK(keys(c) == "AC");
        CHECK_FALSE(c.get("B").has_value());
        CHECK(c.stats().evictions == 0);
    }

    SECTION("missing key") {
        REQUIRE_FALSE(c.remove("Z"));
        CHECK(keys(c) == "ABC");
    }
}

TEST_CASE("clear empties the cache and keeps stats") {
    Cache c(3, Policy::LRU);
    fillABC(c);
    c.get("A");
    c.clear();

    CHECK(c.size() == 0);
    CHECK(c.entries().empty());
    CHECK(c.stats().hits == 1);

    c.put("X", "1");
    CHECK(keys(c) == "X");
}

TEST_CASE("switching policy uses the correct order") {
    SECTION("FIFO to LRU") {
        Cache c(3, Policy::FIFO);
        fillABC(c);
        c.get("A");
        c.setPolicy(Policy::LRU);
        c.put("D", "4");
        CHECK(keys(c) == "CAD");
    }

    SECTION("LRU to FIFO") {
        Cache c(3, Policy::LRU);
        fillABC(c);
        c.get("A");
        c.setPolicy(Policy::FIFO);
        c.put("D", "4");
        CHECK(keys(c) == "BCD");
    }
}

TEST_CASE("capacity one") {
    Cache c(1, Policy::LRU);
    c.put("A", "1");
    c.put("B", "2");

    CHECK(c.size() == 1);
    CHECK(keys(c) == "B");
    CHECK(c.stats().evictions == 1);
}


TEST_CASE("capacity zero or negative is rejected") {
    REQUIRE_THROWS_AS(Cache(0, Policy::LRU), std::invalid_argument);
    REQUIRE_THROWS_AS(Cache(0, Policy::FIFO), std::invalid_argument);
    REQUIRE_THROWS_AS(Cache(-1, Policy::LRU), std::invalid_argument);
    REQUIRE_THROWS_AS(Cache(-100, Policy::FIFO), std::invalid_argument);
}

TEST_CASE("empty cache: get misses and remove returns false") {
    Cache c(3, Policy::FIFO);

    CHECK_FALSE(c.get("A").has_value());
    CHECK_FALSE(c.remove("A"));
    CHECK(c.stats().misses == 1);
    CHECK(c.stats().hits == 0);
    CHECK(c.entries().empty());
}

TEST_CASE("getters report capacity and policy") {
    Cache c(5, Policy::LRU);
    CHECK(c.capacity() == 5);
    CHECK(c.policy() == Policy::LRU);
    c.setPolicy(Policy::FIFO);
    CHECK(c.policy() == Policy::FIFO);
}

TEST_CASE("entries returns keys with their values in order") {
    Cache c(3, Policy::FIFO);
    c.put("A", "1");
    c.put("B", "2");

    auto e = c.entries();
    REQUIRE(e.size() == 2);
    CHECK(e[0].first == "A");
    CHECK(e[0].second == "1");
    CHECK(e[1].first == "B");
    CHECK(e[1].second == "2");
}

TEST_CASE("FIFO: reading keys never changes the order") {
    Cache c(3, Policy::FIFO);
    fillABC(c);
    c.get("C");
    c.get("B");
    c.get("A");

    CHECK(keys(c) == "ABC");
}

TEST_CASE("LRU: reading keys reorders them") {
    Cache c(3, Policy::LRU);
    fillABC(c);
    c.get("A");
    c.get("B");

    CHECK(keys(c) == "CAB");
}

TEST_CASE("updating an existing key in a full cache does not evict") {
    Cache c(3, Policy::FIFO);
    fillABC(c);
    c.put("B", "new");

    CHECK(c.size() == 3);
    CHECK(c.stats().evictions == 0);
    CHECK(c.get("B") == string("new"));
    CHECK(keys(c) == "ABC");
}

TEST_CASE("several evictions in a row are counted (FIFO)") {
    Cache c(2, Policy::FIFO);
    c.put("A", "1");
    c.put("B", "2");
    c.put("C", "3");
    c.put("D", "4");
    c.put("E", "5");

    CHECK(keys(c) == "DE");
    CHECK(c.size() == 2);
    CHECK(c.stats().evictions == 3);
    CHECK_FALSE(c.get("A").has_value());
}

TEST_CASE("several evictions in a row are counted (LRU)") {
    Cache c(2, Policy::LRU);
    c.put("A", "1");
    c.put("B", "2");
    c.get("A");        
    c.put("C", "3");   
    c.put("D", "4");   

    CHECK(keys(c) == "CD");
    CHECK(c.stats().evictions == 2);
}

TEST_CASE("size never exceeds capacity") {
    Cache c(4, Policy::LRU);
    for (int i = 0; i < 50; i++) {
        c.put("k" + to_string(i), "v");
        CHECK(c.size() <= 4);
    }
    CHECK(c.size() == 4);
    CHECK(c.stats().evictions == 46);
}

TEST_CASE("remove the oldest key (FIFO), then keep inserting") {
    Cache c(3, Policy::FIFO);
    fillABC(c);
    REQUIRE(c.remove("A"));

    c.put("D", "4");                
    CHECK(keys(c) == "BCD");
    CHECK(c.stats().evictions == 0);

    c.put("E", "5");                 
    CHECK(c.stats().evictions == 1);
}

TEST_CASE("remove the newest key (FIFO), then evict") {
    Cache c(3, Policy::FIFO);
    fillABC(c);
    REQUIRE(c.remove("C"));

    c.put("D", "4");
    c.put("E", "5");                
    CHECK(keys(c) == "BDE");
}

TEST_CASE("remove keys from LRU list (least recent, middle, most recent)") {
    SECTION("least recently used") {
        Cache c(3, Policy::LRU);
        fillABC(c);
        REQUIRE(c.remove("A"));
        c.put("D", "4");
        c.put("E", "5");             
        CHECK(keys(c) == "CDE");
    }

    SECTION("middle") {
        Cache c(3, Policy::LRU);
        fillABC(c);
        REQUIRE(c.remove("B"));
        c.put("D", "4");
        c.put("E", "5");             
        CHECK(keys(c) == "CDE");
    }

    SECTION("most recently used") {
        Cache c(3, Policy::LRU);
        fillABC(c);
        REQUIRE(c.remove("C"));
        c.put("D", "4");
        c.put("E", "5");             
        CHECK(keys(c) == "BDE");
    }
}

TEST_CASE("remove then insert the same key again goes to the newest position") {
    Cache fifo(3, Policy::FIFO);
    Cache lru(3, Policy::LRU);
    fillABC(fifo);
    fillABC(lru);

    REQUIRE(fifo.remove("A"));
    REQUIRE(lru.remove("A"));
    fifo.put("A", "9");
    lru.put("A", "9");

    CHECK(keys(fifo) == "BCA");
    CHECK(keys(lru) == "BCA");
    CHECK(fifo.get("A") == string("9"));
}

TEST_CASE("remove does not touch hit/miss/eviction counters") {
    Cache c(3, Policy::LRU);
    fillABC(c);
    c.remove("A");
    c.remove("Z");

    CHECK(c.stats().hits == 0);
    CHECK(c.stats().misses == 0);
    CHECK(c.stats().evictions == 0);
}

TEST_CASE("clear then reuse: eviction still works in both policies") {
    Cache c(3, Policy::LRU);
    fillABC(c);
    c.clear();
    fillABC(c);
    c.get("A");
    c.put("D", "4");
    CHECK(keys(c) == "CAD");

    c.setPolicy(Policy::FIFO);
    c.put("E", "5");                 
    CHECK(keys(c) == "CDE");
}

TEST_CASE("stats count hits, misses and evictions together") {
    Cache c(2, Policy::LRU);
    c.put("A", "1");
    c.put("B", "2");
    c.get("A");        
    c.get("Z");        
    c.put("C", "3");   
    c.get("B");        
    c.get("C");       

    Stats s = c.stats();
    CHECK(s.hits == 2);
    CHECK(s.misses == 2);
    CHECK(s.evictions == 1);
}

TEST_CASE("resetStats zeroes counters but keeps data") {
    Cache c(2, Policy::LRU);
    c.put("A", "1");
    c.get("A");
    c.get("Z");
    c.resetStats();

    CHECK(c.stats().hits == 0);
    CHECK(c.stats().misses == 0);
    CHECK(c.stats().evictions == 0);
    CHECK(c.size() == 1);
}

TEST_CASE("empty keys and values are valid") {
    Cache c(2, Policy::FIFO);
    c.put("", "");
    CHECK(c.get("") == string(""));
    CHECK(c.size() == 1);
}


static string listKeys(const Doublelinklist& l) {
    string result;
    for (const auto& item : l.getEntries()) result += item.first;
    return result;
}

TEST_CASE("list: starts empty") {
    Doublelinklist l;
    CHECK(l.isEmpty());
    CHECK(l.getLength() == 0);
    CHECK(l.popFront() == "");
    CHECK(l.popBack() == "");
}

TEST_CASE("list: insertFront and insertBack keep the right order") {
    Doublelinklist l;
    l.insertBack("B", "");
    l.insertBack("C", "");
    l.insertFront("A", "");

    CHECK(listKeys(l) == "ABC");
    CHECK(l.getLength() == 3);
    CHECK_FALSE(l.isEmpty());
}

TEST_CASE("list: popFront and popBack") {
    Doublelinklist l;
    l.insertBack("A", "");
    l.insertBack("B", "");
    l.insertBack("C", "");

    CHECK(l.popFront() == "A");
    CHECK(l.popBack() == "C");
    CHECK(listKeys(l) == "B");
    CHECK(l.popBack() == "B");
    CHECK(l.isEmpty());
}

TEST_CASE("list: moveToFront") {
    Doublelinklist l;
    Node* a = l.insertBack("A", "");
    Node* b = l.insertBack("B", "");
    Node* c = l.insertBack("C", "");

    l.moveToFront(c);
    CHECK(listKeys(l) == "CAB");
    l.moveToFront(c);                 
    CHECK(listKeys(l) == "CAB");
    l.moveToFront(b);
    CHECK(listKeys(l) == "BCA");
    l.moveToFront(a);
    CHECK(listKeys(l) == "ABC");
    CHECK(l.getLength() == 3);
}

TEST_CASE("list: removeNode for first, middle and last") {
    Doublelinklist l;
    Node* a = l.insertBack("A", "");
    Node* b = l.insertBack("B", "");
    Node* c = l.insertBack("C", "");
    Node* d = l.insertBack("D", "");

    l.removeNode(b);
    CHECK(listKeys(l) == "ACD");
    l.removeNode(a);
    CHECK(listKeys(l) == "CD");
    l.removeNode(d);
    CHECK(listKeys(l) == "C");
    l.removeNode(c);
    CHECK(l.isEmpty());
    CHECK(l.getLength() == 0);
}

TEST_CASE("list: nullptr is ignored and clear empties the list") {
    Doublelinklist l;
    l.insertBack("A", "");
    l.insertBack("B", "");

    l.removeNode(nullptr);
    l.moveToFront(nullptr);
    CHECK(l.getLength() == 2);

    l.clear();
    CHECK(l.isEmpty());
    l.insertBack("X", "");
    CHECK(listKeys(l) == "X");
}