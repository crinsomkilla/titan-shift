#include "../src/travel.h"
#include <cassert>
#include <cstdio>
#include <initializer_list>

struct Worker {
    int priority;
    bool mine, named;
    unsigned changes = 0, closed = 0;
    bool refuse = false;
};

struct FakeApi {
    using Handle = Worker*;
    static constexpr int normal = 0;
    static bool belongsToGame(Handle h) { return h->mine; }
    static bool same(Handle a, Handle b) { return a == b; }
    static bool low(int p) { return p == -1 || p == -2; }
    static bool isLoader(Handle h) { return h->named; }
    static int priority(Handle h) { return h->priority; }
    static bool set(Handle h, int p) {
        assert(h->mine && h->named);
        if (h->refuse) return false;
        ++h->changes;
        h->priority = p;
        return true;
    }
    static void close(Handle h) { ++h->closed; }
};

static void eligible() {
    using namespace Travel;
    assert(loader(L"AppDefaultResourceLoader"));
    assert(loader(L"KIDSTS[s1:ResourceLoad] #4"));
    assert(loader(L"KIDSTS[s1:ResourceLoad0]"));
    assert(!loader(nullptr) && !loader(L"AppDefaultResourceLoaderBackup"));
    assert(!loader(L"KIDSTS[s1:ResourceLoader]") && !loader(L"RenderThread"));
    NormalPriority<FakeApi> group;
    Worker slow{-1,true,true}, slow2{-2,true,true}, high{1,true,true}, foreign{-1,false,true};
    Worker ordinary{0,true,true}, other{-1,true,false}, idle{-15,true,true}, deny{-2,true,true};
    deny.refuse = true;
    for (Worker* w : {&foreign,&ordinary,&other,&idle,&high,&deny}) {
        group.consider(w);
        assert(w->closed == 1 && !w->changes);
    }
    assert(group.count == 0 && !group.changed);
    group.consider(&slow);
    group.consider(&slow2);
    group.consider(&slow);
    assert(group.count == 2 && group.changed == 2 && slow.priority == 0 && slow2.priority == 0);
    slow2.priority = 1; // game changed its mind
    group.restore();
    group.restore();
    assert(slow.priority == -1 && slow.changes == 2 && slow.closed == 2);
    assert(slow2.priority == 1 && slow2.changes == 1 && slow2.closed == 1);
    Worker bad{-1,true,true};
    group.consider(&bad);
    bad.refuse = true;
    group.restore();
    assert(group.restoreFailed == 1 && bad.closed);
}

static void timing() {
    using namespace Travel;
    AutoWindow w;
    const uint64_t burst = 4*1024*1024;
    assert(!w.frame(0,false,true,burst));
    assert(!w.frame(251,true,false,burst));
    assert(!w.frame(500,true,true,burst-1));
    assert(w.frame(750,true,true,burst));
    assert(w.frame(1250,true,true,0));
    assert(!w.frame(3750,true,true,0));
    assert(w.frame(5000,true,true,burst));
    assert(!w.frame(5250,false,true,burst)); // gameplay returned
    assert(w.frame(7000,true,true,burst));
    assert(!w.frame(7250,true,false,burst)); // pause/focus loss
    for (uint32_t i=0;i<45000;i+=250) assert(w.frame(UINT32_MAX-500+i,true,true,burst));
    assert(!w.frame(UINT32_MAX-500+45000,true,true,burst));
    assert(w.timedOut && !w.frame(48000,true,true,burst));
    assert(!w.frame(48250,false,true,burst) && !w.timedOut);
    assert(w.frame(48500,true,true,burst));
    ReadMonitor io;
    assert(io.due(0) && !io.record(0,true,true,20*burst));
    assert(!io.due(249) && io.due(250));
    assert(!io.record(250,false,true,21*burst));
    assert(!io.record(500,true,false,22*burst));
    assert(!io.record(1500,true,true,45*burst)); // sample gap
    assert(!io.record(1750,true,true,1)); // discontinuous counter
    assert(!io.detected);
    assert(io.record(2000,true,true,burst+1) && io.detected);
    assert(!io.record(2250,false,true,burst+1) && io.detected);
    assert(io.total == 26*burst);
    Trials t;
    assert(!t.record(100,0,false) && !t.record(120000,0,false));
    const uint32_t times[] = {18000,12500,13500,25000,16000,13000};
    for (unsigned i=0; i<6; ++i) {
        assert(t.assisted() == (i == 1 || i == 2 || i == 5));
        assert(t.record(times[i],i == 2 ? 0 : 2,i != 4));
    }
    assert(!t.record(20000,1,true) && t.matched == 2 && t.detected == 5);
    assert(median(t.a) == 18000 && median(t.b) == 13000);
}

int main() {
    eligible();
    timing();
    std::puts("PASS: opt-in travel comparisons, eligible Windows loaders, bounded timing and priority restoration");
}
