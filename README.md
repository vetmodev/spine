<div align="center">

# spine

**A header-only, allocation-free SPSC queue for C++20.**

[![ci](https://github.com/vetmodev/spine/actions/workflows/ci.yml/badge.svg)](https://github.com/vetmodev/spine/actions/workflows/ci.yml)
![cpp](https://img.shields.io/badge/C%2B%2B-20-00599C?logo=cplusplus&logoColor=white)
![deps](https://img.shields.io/badge/dependencies-none-2ea043)
![license](https://img.shields.io/badge/license-MIT-blue)

</div>

---

## What it is

A bounded ring buffer between one producer thread and one consumer thread. No locks, no allocations after construction, no virtual calls. Capacity is a compile-time power of two.

```cpp
#include "spine/spsc_queue.h"

spine::SpscQueue<Event, 1024> queue;

if (queue.push(event)) {
    // accepted
}

if (auto next = queue.pop()) {
    handle(*next);
}
```

## Why it is correct

```
producer:  write slot -> tail.store(release)
consumer:  tail.load(acquire) -> read slot -> head.store(release)
producer:  head.load(acquire)  (before reusing a slot)
```

- The release store on `tail` cannot be reordered before the slot write; the acquire load on `tail` cannot be reordered after the slot read.
- `head` uses the same pairing in the other direction, so a slot is never overwritten while the consumer is reading it.
- Each index has exactly one writer, so an atomic load/store is enough — no compare-and-swap, no lock, no contention beyond a cache line.
- `head` and `tail` are on separate cache lines (`alignas(64)`) to avoid false sharing between the two threads.

## API

| Member | Behaviour |
|---|---|
| `SpscQueue<T, Capacity>` | `Capacity` must be a power of two ≥ 2; enforced at compile time |
| `push(const T&)`, `push(T&&)`, `emplace(args...)` | Returns false when full |
| `pop()` | Returns `std::optional<T>`; destroys the slot after moving out |
| `empty()`, `size()` | Sampling; exact when only the consumer observes |
| `capacity()` | Compile-time constant |

## Testing

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
ctest --test-dir build --output-on-failure
```

The suite covers FIFO order, full/empty edges, wrap-around across the boundary, move-only types (`std::unique_ptr`), destruction of elements left in the queue, and a 200k-element transfer between two threads with a checksum.

## Limits

- **Single producer, single consumer.** Not MPMC; that needs a different algorithm.
- **Bounded.** `push` returns false instead of growing or blocking.
- **No lock-free guarantees beyond this pattern**; it is correct by the C++ memory model for exactly two threads.

## License

MIT — see [LICENSE](LICENSE).
