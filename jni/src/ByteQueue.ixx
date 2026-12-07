module;
#include <cstdint>
#include <cstring>
#include <memory>
#include <stdexcept>
export module ByteQueue;

export class ByteQueue {
    std::unique_ptr<uint8_t[]> buffer;

    uint32_t elementSize;
    uint32_t capacity;
    uint32_t mask;

    uint32_t head = 0;
    uint32_t tail = 0;
    uint32_t count = 0;

public:
    ByteQueue(const uint32_t elementSize, const uint32_t capacity)
        : elementSize(elementSize),
          capacity(capacity),
          mask(capacity - 1) {

        if (elementSize == 0 ||
            capacity == 0 ||
            (capacity & (capacity - 1)) != 0
        ) {
            throw std::invalid_argument("capacity must be a power of two");
        }

        buffer = std::make_unique<uint8_t[]>(
            static_cast<size_t>(elementSize) * capacity
        );
    }

    // 入队
    bool enqueue(const uint8_t* data) noexcept {
        if (count == capacity)
            return false;

        std::memcpy(
            buffer.get() + static_cast<size_t>(tail) * elementSize,
            data,
            elementSize
        );

        tail = (tail + 1) & mask;
        ++count;

        return true;
    }

    // 出队
    bool dequeue(uint8_t* out) noexcept {
        if (count == 0)
            return false;

        std::memcpy(
            out,
            buffer.get() + static_cast<size_t>(head) * elementSize,
            elementSize
        );

        head = (head + 1) & mask;
        --count;

        return true;
    }

    uint32_t size() const noexcept { return count; }

    uint32_t getCapacity() const noexcept { return capacity; }

    bool empty() const noexcept { return count == 0; }

    bool full() const noexcept { return count == capacity; }

    void clear() noexcept {
        head = 0;
        tail = 0;
        count = 0;
    }
};