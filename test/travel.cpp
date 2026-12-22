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

    // The old release stopped scanning at 16. Count already-normal and
    // excess named workers, but bound retained handles and never double-set.
    Worker pool[70] = {};
    NormalPriority<FakeApi> many;
    many.beginScan();
    for (auto& w : pool) {
        w = {-1,true,true};
        many.consider(&w);
    }
    assert(many.peak == 70 && many.count == 64 && many.skipped == 6);
    many.beginScan();
    for (int i=0; i<25; ++i) many.consider(&pool[i]);
    assert(many.changed == 64 && many.peak == 70 && many.named == 25);
    many.restore();
    for (unsigned i=0; i<70; ++i) {
        assert(pool[i].priority == -1 && pool[i].changes == (i<64 ? 2u : 0u));
        assert(pool[i].closed == (i<25 ? 2u : 1u));
    }
}

struct FakeClock {
    static uint32_t sample[6];
    static unsigned at, begins, ends;
    static bool modern, canBegin, canEnd;
    static void reset() { at = begins = ends = 0; modern = canBegin = canEnd = true; }
    static bool supported() { return modern; }
    static uint32_t sleepUs() { assert(at < 6); return sample[at++]; }
    static bool begin() { ++begins; return canBegin; }
    static bool end() { ++ends; return canEnd; }
};
uint32_t FakeClock::sample[6] = {15000,14600,400,1200,9000,1100};
unsigned FakeClock::at, FakeClock::begins, FakeClock::ends;
bool FakeClock::modern, FakeClock::canBegin, FakeClock::canEnd;
static void clockTest() {
    using C = FakeClock;
    Travel::Timer<C> t;
    C::reset();
    t.start(false);
    C::modern = false;
    t.start(true);
    assert(!C::at && !C::begins);
    C::reset();
    t.start(true);
    t.start(true);
    assert(t.held && t.improved && t.before == 14600 && t.after == 1200);
    t.stop(); t.stop();
    assert(!t.held && C::begins == 1 && C::ends == 1);
    C::reset(); t = {};
    C::canBegin = false;
    t.start(true); t.stop();
    assert(t.requestFailed && !C::ends && !t.held);
    C::reset(); t = {};
    C::canEnd = false;
    t.start(true); t.stop();
    assert(t.restoreFailed && t.held);
    C::canEnd = true; t.stop();
    assert(!t.held && C::ends == 2);
    C::reset(); t = {};
    C::sample[3] = 9000;
    t.start(true);
    assert(!t.held && !t.improved && C::ends == 1);
    C::reset(); t = {};
    C::sample[0] = 1560;
    t.start(true);
    assert(!C::begins && !t.held);
}

static void streams() {
    using namespace Travel;
    const uint64_t mb = 1ull<<20;
    ReadMonitor io;
    for (int i=0; i<4; ++i) assert(!io.record(i*250,false,true,i*mb));
    assert(io.record(1000,true,true,4*mb) && io.window.reason == Reads);
    assert(io.record(1250,true,true,4*mb,600,true));
    assert(io.record(1500,true,true,4*mb,1000,true));
    assert(io.window.reason == (Reads|Copies) && io.copyTotal == 400);
    assert(!io.record(1750,false,true,4*mb,1400,true));
    io = {};
    assert(!io.record(0,true,true,0,UINT32_MAX-30,true));
    assert(io.record(250,true,true,0,225,true)); // 32-bit submit count wraps
    assert(io.window.reason == Copies && io.copyTotal == 256);
    assert(!io.record(500,true,false,0,700,true));
    assert(!io.record(750,true,true,0,701,true)); // rejected pause is not a lead-in
    io = {};
    assert(!io.record(0,true,true,0));
    for (uint32_t i=1; i<=180; ++i) assert(io.record(i*250,true,true,0,i*500,true) == (i>1));
    assert(!io.record(45500,true,true,0,91000,true));
    assert(io.window.timedOut);
    assert(!io.record(47500,true,true,0,93000,true));
    assert(!io.record(47750,true,true,0,94000,true));
    assert(!io.record(48000,false,true,0,95000,true));
    assert(io.record(48250,true,true,0,96000,true));
    ScoutGap gap;
    assert(!gap.frame(0,true,true,true) && !gap.frame(4000,false,true,false)); // title
    assert(!gap.frame(4250,true,true,true));
    assert(!gap.frame(4500,true,true,false));
    assert(gap.frame(18000,false,true,false) && gap.duration == 14000 && gap.helped);
    assert(!gap.frame(18250,true,true,true) && !gap.frame(19000,true,false,false));
    assert(!gap.frame(20500,false,true,false)); // a pause invalidates the estimate
    assert(!gap.frame(20750,true,true,false) && gap.frame(24000,false,true,false) && !gap.helped);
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
    clockTest();
    streams();
    timing();
    std::puts("PASS: travel comparisons, rolling IO/copy signals, timer probes, Scout gaps and bounded priority restoration");
}
