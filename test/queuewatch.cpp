#include "../src/queuewatch.h"
#include <cassert>
#include <cstdio>
#include <thread>
#include <vector>

struct Queue {
    int type;
};
static int describe(Queue* q) {
    return q->type;
}
int main() {
    QueueWatch<Queue> watch;
    Queue queues[96] = {};
    for (int i = 0; i < 96; ++i) queues[i].type = i % 2;
    bool known = true;
    assert(!watch.submissions(1, known) && !known);
    watch.note(nullptr, describe);
    watch.note(&queues[1], describe);
    // A contended registration may be skipped. Subsequent submissions
    // must converge on one slot for each queue.
    std::vector<std::thread> workers;
    for (unsigned i = 0; i < 16; ++i)
        workers.emplace_back([&, i] {
            for (unsigned j = 0; j < 5000; ++j) {
                watch.note(&queues[(i + j) % 96], describe);
                const int count = watch.count();
                assert(count >= 0 && count <= 32);
                for (int k = 0; k < count; ++k) {
                    const auto& seen = watch.slots[k];
                    assert(seen.q && seen.q->type == seen.type && seen.n);
                }
            }
        });
    for (auto& thread : workers) thread.join();
    assert(watch.count() == 32);
    for (int i = 0; i < 32; ++i)
        for (int j = 0; j < i; ++j) assert(watch.slots[i].q != watch.slots[j].q);
    const unsigned start = watch.submissions(1, known);
    assert(known && start);
    unsigned copies = 0;
    for (int i = 0; i < 32; ++i) {
        Queue* q = watch.slots[i].q;
        if (q->type == 1) ++copies;
        watch.note(q, describe);
    }
    assert(watch.submissions(1, known) == start + copies);
    std::puts("PASS: concurrent queue registration, publication, fixed capacity and copy counts");
}
