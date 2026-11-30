#pragma once

#include <atomic>
#include <cstddef>
#include <memory>
#include <optional>
#include <type_traits>
#include <utility>

namespace spine {

/// A bounded single-producer/single-consumer queue with no allocations after
/// construction.
///
/// Capacity must be a power of two so the index wrap is a mask. The producer
/// writes the slot and then publishes the index with a release store; the
/// consumer reads the index with an acquire load before touching the slot.
/// Each index has exactly one writer, so no compare-and-swap is required.
template <typename T, std::size_t Capacity>
class SpscQueue {
    static_assert(Capacity >= 2, "capacity must be at least 2");
    static_assert((Capacity & (Capacity - 1)) == 0, "capacity must be a power of two");

public:
    SpscQueue() = default;
    ~SpscQueue() { destroy_all(); }

    SpscQueue(const SpscQueue&) = delete;
    SpscQueue& operator=(const SpscQueue&) = delete;
    SpscQueue(SpscQueue&&) = delete;
    SpscQueue& operator=(SpscQueue&&) = delete;

    /// Constructs an element in place. Returns false when the queue is full.
    template <typename... Args>
    bool emplace(Args&&... args) {
        const std::size_t tail = tail_.load(std::memory_order_relaxed);
        const std::size_t head = head_.load(std::memory_order_acquire);
        if (tail - head == Capacity) {
            return false;
        }
        ::new (static_cast<void*>(slot(tail))) T(std::forward<Args>(args)...);
        tail_.store(tail + 1, std::memory_order_release);
        return true;
    }

    bool push(const T& value) { return emplace(value); }
    bool push(T&& value) { return emplace(std::move(value)); }

    /// Removes the oldest element. Returns std::nullopt when empty.
    std::optional<T> pop() {
        const std::size_t head = head_.load(std::memory_order_relaxed);
        if (head == tail_.load(std::memory_order_acquire)) {
            return std::nullopt;
        }
        T* item = slot(head);
        std::optional<T> out(std::in_place, std::move(*item));
        item->~T();
        head_.store(head + 1, std::memory_order_release);
        return out;
    }

    bool empty() const {
        return head_.load(std::memory_order_acquire) == tail_.load(std::memory_order_acquire);
    }

    /// Approximate under concurrency: it samples the two indices.
    std::size_t size() const {
        const std::size_t head = head_.load(std::memory_order_acquire);
        const std::size_t tail = tail_.load(std::memory_order_acquire);
        return tail - head;
    }

    static constexpr std::size_t capacity() { return Capacity; }

private:
    T* slot(std::size_t index) {
        return reinterpret_cast<T*>(&storage_[(index & (Capacity - 1)) * sizeof(T)]);
    }

    void destroy_all() {
        if constexpr (!std::is_trivially_destructible_v<T>) {
            const std::size_t head = head_.load(std::memory_order_relaxed);
            const std::size_t tail = tail_.load(std::memory_order_relaxed);
            for (std::size_t i = head; i != tail; ++i) {
                slot(i)->~T();
            }
        }
    }

    alignas(64) std::atomic<std::size_t> head_{0};
    alignas(64) std::atomic<std::size_t> tail_{0};
    alignas(T) unsigned char storage_[sizeof(T) * Capacity];
};

}  // namespace spine
