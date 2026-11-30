#include "spine/spsc_queue.h"

#include <atomic>
#include <cstdio>
#include <memory>
#include <thread>

static int failures = 0;

#define CHECK(cond)                                                          \
    do {                                                                     \
        if (!(cond)) {                                                       \
            std::fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); \
            ++failures;                                                      \
        }                                                                    \
    } while (0)

namespace {

struct Counted {
    static inline int alive = 0;
    int value;

    explicit Counted(int v) : value(v) { ++alive; }
    Counted(const Counted& other) : value(other.value) { ++alive; }
    Counted(Counted&& other) noexcept : value(other.value) { ++alive; }
    ~Counted() { --alive; }
};

void test_basic_order() {
    spine::SpscQueue<int, 4> queue;
    CHECK(queue.empty());
    CHECK(queue.size() == 0);

    CHECK(queue.push(1));
    CHECK(queue.push(2));
    CHECK(queue.push(3));
    CHECK(queue.size() == 3);

    CHECK(queue.pop().value() == 1);
    CHECK(queue.pop().value() == 2);
    CHECK(queue.pop().value() == 3);
    CHECK(!queue.pop().has_value());
    CHECK(queue.empty());
}

void test_capacity_and_full() {
    spine::SpscQueue<int, 2> queue;
    CHECK(queue.capacity() == 2);
    CHECK(queue.push(10));
    CHECK(queue.push(20));
    CHECK(!queue.push(30));
    CHECK(queue.size() == 2);
    CHECK(queue.pop().value() == 10);
    CHECK(queue.push(30));
}

void test_wrap_around() {
    spine::SpscQueue<int, 4> queue;
    CHECK(queue.push(1));
    CHECK(queue.push(2));
    CHECK(queue.push(3));
    CHECK(queue.pop().value() == 1);
    CHECK(queue.push(4));
    CHECK(queue.pop().value() == 2);
    CHECK(queue.push(5));
    CHECK(queue.pop().value() == 3);
    CHECK(queue.push(6));

    CHECK(queue.pop().value() == 4);
    CHECK(queue.pop().value() == 5);
    CHECK(queue.pop().value() == 6);
    CHECK(queue.empty());
}

void test_move_only_type() {
    spine::SpscQueue<std::unique_ptr<int>, 4> queue;
    CHECK(queue.push(std::make_unique<int>(7)));
    std::optional<std::unique_ptr<int>> out = queue.pop();
    CHECK(out.has_value());
    CHECK(**out == 7);
}

void test_destructor_runs_for_remaining_elements() {
    Counted::alive = 0;
    {
        spine::SpscQueue<Counted, 4> queue;
        CHECK(queue.push(Counted(1)));
        CHECK(queue.push(Counted(2)));
        CHECK(Counted::alive == 2);
    }
    CHECK(Counted::alive == 0);
}

void test_concurrent_transfer() {
    constexpr int count = 200000;
    spine::SpscQueue<int, 1024> queue;
    std::atomic<long long> sum{0};

    std::thread producer([&queue] {
        for (int i = 1; i <= count; ++i) {
            while (!queue.push(i)) {
                std::this_thread::yield();
            }
        }
    });

    std::thread consumer([&queue, &sum] {
        int seen = 0;
        while (seen < count) {
            auto value = queue.pop();
            if (!value) {
                std::this_thread::yield();
                continue;
            }
            sum.fetch_add(*value, std::memory_order_relaxed);
            ++seen;
        }
    });

    producer.join();
    consumer.join();

    const long long expected = static_cast<long long>(count) * (count + 1) / 2;
    CHECK(sum.load() == expected);
    CHECK(queue.empty());
}

}  // namespace

int main() {
    test_basic_order();
    test_capacity_and_full();
    test_wrap_around();
    test_move_only_type();
    test_destructor_runs_for_remaining_elements();
    test_concurrent_transfer();

    if (failures != 0) {
        std::fprintf(stderr, "%d check(s) failed\n", failures);
        return 1;
    }
    std::printf("ok\n");
    return 0;
}
