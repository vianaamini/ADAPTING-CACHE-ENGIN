
#ifndef RING_BUFFER_H
#define RING_BUFFER_H

#include <vector>
#include <string>

class RingBuffer {
private:
    std::vector<std::string> data;

    int start;
    int count;
    int capacity;

public:
    RingBuffer(int capacity);

    void push(const std::string& key);

    std::vector<std::string> getAll() const;

    int getSize() const;

    int getCapacity() const;

    bool isEmpty() const;

    bool isFull() const;

    void clear();
};

#endif
