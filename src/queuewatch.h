#pragma once
#include <atomic>
#include <cstdint>

// The same ExecuteCommandLists hook may run on several render/streaming
// threads at once. Publish a fully initialized slot, never wait for another
// submitter, and never change the game's work or retain a COM reference.
template <typename Queue, unsigned Capacity = 32> struct QueueWatch {
    struct Slot {
        Queue* q = nullptr;
        int type = -1;
        std::atomic<uint32_t> n{0};
    };
    Slot slots[Capacity] = {};
    std::atomic<int> used{0};
    std::atomic_flag inserting = ATOMIC_FLAG_INIT;

    int count() const { return used.load(std::memory_order_acquire); }
    bool found(Queue* q, int start, int limit) {
        for (int i = start; i < limit; ++i) {
            if (slots[i].q != q) continue;
            slots[i].n.fetch_add(1, std::memory_order_relaxed);
            return true;
        }
        return false;
    }
    void note(Queue* q, int (*describe)(Queue*)) {
        const int before = count();
        if (!q || found(q, 0, before) || before >= (int)Capacity ||
            inserting.test_and_set(std::memory_order_acquire))
            return;
        const int at = count();
        if (at < (int)Capacity && !found(q, before, at)) {
            Slot& slot = slots[at];
            slot.q = q;
            slot.type = describe(q);
            slot.n.store(1, std::memory_order_relaxed);
            used.store(at + 1, std::memory_order_release);
        }
        inserting.clear(std::memory_order_release);
    }
    // A worker can sample submission counts without dereferencing any
    // queue. Unknown means no queue of that type has been observed yet.
    uint32_t submissions(int type, bool& known) const {
        known = false;
        uint32_t total = 0;
        const int end = count();
        for (int i = 0; i < end; ++i)
            if (slots[i].type == type) {
                known = true;
                total += slots[i].n.load(std::memory_order_relaxed);
            }
        return total;
    }
};
