// Exercise the same manual/automatic worker loop as the Windows build.
// IO, queue activity, keys, timing and loader handles are synthetic.
#include "../src/travel.h"
#include <cassert>
#include <cstdio>
#include <cstdarg>
#include <cstring>
#include <string>

using DWORD = uint32_t;
using HANDLE = int*;
static DWORD tick;
static bool f5, playing = true, scout = true, readable = true;
static bool g_drive, g_tfBusy, g_transformed, g_timerAssist = true;
static int g_travelKey = 116, g_travelMode = 2, g_poolMode = 4;
static uint64_t bytes;
static uint32_t submissions, scans;
static std::string report;
static DWORD GetTickCount() {
    return tick;
}
static int GetAsyncKeyState(int key) {
    assert(key == 116);
    return f5 ? 0x8000 : 0;
}
static bool PlayRecent() {
    return playing;
}
static bool timer;
struct TravelClock {
    static bool supported() { return true; }
    static uint32_t sleepUs() { return timer ? 1500 : 12500; }
    static bool begin() {
        assert(!timer);
        timer = true;
        return true;
    }
    static bool end() {
        assert(timer);
        timer = false;
        return true;
    }
};
namespace Transfer {
struct Sample {};
} // namespace Transfer
struct IO_COUNTERS {
    uint64_t ReadTransferCount;
};
static int GetCurrentProcess() {
    return 1;
}
static bool GetProcessIoCounters(int, IO_COUNTERS* c) {
    c->ReadTransferCount = bytes;
    return readable;
}
static constexpr int D3D12_COMMAND_LIST_TYPE_COPY = 3;
static struct {
    uint32_t submissions(int, bool& known) {
        known = true;
        return ::submissions;
    }
} g_queues;
static struct {
    bool read(Transfer::Sample&) { return scout; }
} g_scoutView;
static int threads[24];
struct GameLoaders {
    using Handle = HANDLE;
    static constexpr int normal = 0;
    static bool belongsToGame(Handle) { return true; }
    static bool isLoader(Handle) { return true; }
    static bool same(Handle a, Handle b) { return a == b; }
    static int priority(Handle h) { return *h; }
    static bool low(int n) { return n == -1; }
    static bool set(Handle h, int p) {
        *h = p;
        return true;
    }
    static void close(Handle) {}
};
static uint64_t LoaderCPU(HANDLE) {
    return tick * 100ull + 1;
}
static void ScanGameLoaders(Travel::NormalPriority<GameLoaders>& group) {
    ++scans;
    for (int& thread : threads) group.consider(&thread);
}
static void Card(const char*, const char*, int, int, int) {
}
static void Log(const char* fmt, ...) {
    char line[480];
    va_list args;
    va_start(args, fmt);
    const int n = vsnprintf(line, sizeof(line), fmt, args);
    va_end(args);
    assert(n > 0 && n < (int)sizeof(line));
    report += line;
}
#ifndef _WIN32
#define _TRUNCATE 0
#define _snprintf_s(buf, sz, unused, ...) snprintf(buf, sz, __VA_ARGS__)
#endif
#include "../src/travelworker.inc"

static void poll(DWORD ms = 250, unsigned mb = 0, unsigned copy = 0, bool focus = true) {
    tick += ms;
    bytes += mb * 1048576ull;
    submissions += copy;
    TravelTick(focus);
}
static void active(bool enabled) {
    assert(g_adjusting == enabled && timer == (enabled && g_timerAssist));
    for (int thread : threads) assert(thread == (enabled ? 0 : -1));
}
static bool contains(const char* text) {
    return report.find(text) != std::string::npos;
}
static void press() {
    f5 = true;
    poll(31);
    poll(31); // holding F5 must not end a run
    f5 = false;
    poll(31);
}
int main() {
    for (int& thread : threads) thread = -1;
    poll();
    for (int i = 0; i < 12; ++i) poll(250, 6, 900);
    active(false);
    scout = false; // the game pool can continue ticking
    poll();
    active(true);
    for (int i = 0; i < 116; ++i) poll(250, 0, 820);
    active(true); // copies continue long after disk activity
    scout = true;
    poll(453);
    active(false);
    assert(contains("interval 29453 ms") && contains("raised=24") && contains("estimated Scout gap"));
    assert(contains("copy submits=") && contains("timer helped=1") && contains("restore failures=0"));
    assert(scans > 1 && scans < 32);
    playing = false;
    poll(250, 6);
    active(true);
    poll(31, 0, 0, false);
    active(false); // focus loss
    poll();
    poll(250, 4);
    active(true);
    g_poolMode = 14;
    poll();
    active(false);
    g_poolMode = 4;
    poll(250, 4);
    active(true);
    g_tfBusy = true;
    poll(31);
    active(false);
    g_tfBusy = false;
    poll();
    poll(250, 4);
    active(true);
    readable = false;
    poll();
    active(false);
    readable = true;
    poll();
    poll(250, 4);
    active(true);
    // First F5 cancels automatic assistance and starts a clean baseline.
    press();
    assert(g_measuring);
    for (int i = 0; i < 20; ++i) {
        poll(250, 8);
        active(false);
    }
    playing = true;
    press();
    active(false);
    assert(!g_measuring && g_trials.run == 1);
    press();
    active(true);
    for (int i = 0; i < 16; ++i) poll();
    press();
    active(false);
    assert(contains("First pair") && g_trials.run == 2 && g_trials.matched == 1);
    playing = false;
    g_timerAssist = false;
    poll();
    poll(250, 4);
    active(true);
    for (int i = 0; i < 180; ++i) poll(250, 4);
    active(false);
    poll(250, 4);
    active(false);
    g_travelMode = 1;
    press();
    active(true);
    poll(45000, 4);
    active(false);
    assert(g_measuring);
    poll(75001);
    active(false);
    assert(!g_measuring && g_trials.run == 2); // auto-discard incomplete run
    g_travelMode = 0;
    press();
    active(false);
    assert(!g_measuring);
    std::puts("PASS: simulated Windows travel loop, 29.453 s window, F5 baseline override, focus, shifts and "
              "timeout");
}
