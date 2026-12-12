#include <iostream>
#include "cache.hpp"
using namespace std;

int main() {
    Cache cache(3, Policy::FIFO);
    cout << "Cache capacity: " << cache.capacity() << '\n';
}