
#include "ring_buffer.hpp"
#include <stdexcept>

RingBuffer::RingBuffer(int capacity) {
    if (capacity <= 0) {
        throw std::invalid_argument("Capacity must be positive");
    }

    this->capacity = capacity;
    data.resize(capacity);

    start = 0;
    count = 0;
}

void RingBuffer::push(const std::string& key) {

    if (count < capacity) {

        int index = (start + count) % capacity;

        data[index] = key;

        count++;
    }
    else {

        data[start] = key;

        start = (start + 1) % capacity;
    }
}

std::vector<std::string> RingBuffer::getAll() const {

    std::vector<std::string> result;

    for (int i = 0; i < count; i++) {

        int index = (start + i) % capacity;

        result.push_back(data[index]);
    }

    return result;
}

int RingBuffer::getSize() const {
    return count;
}

int RingBuffer::getCapacity() const {
    return capacity;
}

bool RingBuffer::isEmpty() const {
    return count == 0;
}

bool RingBuffer::isFull() const {
    return count == capacity;
}

void RingBuffer::clear() {

    start = 0;
    count = 0;

}
