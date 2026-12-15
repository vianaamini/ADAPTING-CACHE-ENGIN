#include <iostream>
#include "cache.hpp"
#include "cli.hpp"

using namespace std;

int main()
{
    Cache cache(3, Policy::FIFO);
    cout << "Cache capacity: " << cache.capacity() << '\n';

    CliApp app(100, 25);
    return app.run();
}