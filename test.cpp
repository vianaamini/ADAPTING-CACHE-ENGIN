
#include <iostream>
#include "ring_buffer.h"

using namespace std;

int main() {

    RingBuffer buffer(5);

    buffer.push("A");
    buffer.push("B");
    buffer.push("C");
    buffer.push("D");
    buffer.push("E");

    cout << "First state: ";

    for (string key : buffer.getAll()) {
        cout << key << " ";
    }

    cout << endl;

    buffer.push("F");

    cout << "Second state: ";

    for (string key : buffer.getAll()) {
        cout << key << " ";
    }

    cout << endl;

    buffer.push("G");

    cout << "Third state: ";

    for (string key : buffer.getAll()) {
        cout << key << " ";
    }

    cout << endl;

    cout << "Size: " << buffer.getSize() << endl;

    return 0;
}
