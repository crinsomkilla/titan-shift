// Optional Windows PC travel experiment. Worker only. No game addresses,
// global timer changes, affinity changes, files, or external processes.
// The public loader names are also documented by the AOT3 VRAM Pool Fix.
#include <tlhelp32.h>
#include "travel.h"
static int g_travelMode = 0; // 0 off, 1 six manual measurements, 2 during inferred loads
static int g_travelKey = VK_F5;

struct GameLoaders {
    using Handle = HANDLE;
    static constexpr int normal = THREAD_PRIORITY_NORMAL;
    static bool belongsToGame(HANDLE h) { return GetProcessIdOfThread(h) == GetCurrentProcessId(); }
    static bool same(HANDLE a, HANDLE b) { return GetThreadId(a) == GetThreadId(b); }
    static int priority(HANDLE h) { return GetThreadPriority(h); }
    static bool low(int p) { return p == THREAD_PRIORITY_BELOW_NORMAL || p == THREAD_PRIORITY_LOWEST; }
    static bool set(HANDLE h, int p) { return SetThreadPriority(h,p) != 0; }
    static void close(HANDLE h) { CloseHandle(h); }
    static bool isLoader(HANDLE h) {
        using Describe = HRESULT (WINAPI*)(HANDLE,PWSTR*);
        static auto describe = (Describe)GetProcAddress(GetModuleHandleW(L"kernel32.dll"),"GetThreadDescription");
        PWSTR name = nullptr;
        if (!describe || FAILED(describe(h,&name))) return false;
        const bool match = Travel::loader(name);
        if (name) LocalFree(name);
        return match;
    }
};
static Travel::NormalPriority<GameLoaders> g_priority;
static Travel::ReadMonitor g_transition;
static Travel::Trials g_trials;
static bool g_adjusting = false, g_measuring = false;
static DWORD g_travelStart = 0, g_travelScanAt = 0;
static void ScanGameLoaders() {
    HANDLE list = CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD,0);
    if (list == INVALID_HANDLE_VALUE) return;
    THREADENTRY32 e = {};
    e.dwSize = sizeof(e);
    if (Thread32First(list,&e)) do {
        if (e.th32OwnerProcessID == GetCurrentProcessId() && e.th32ThreadID != GetCurrentThreadId()) {
            // Verify the handle's owner again after opening it, before any
            // other inspection. Ask for only the two limited permissions.
            HANDLE h = OpenThread(THREAD_QUERY_LIMITED_INFORMATION | THREAD_SET_LIMITED_INFORMATION,
                                  FALSE,e.th32ThreadID);
            g_priority.consider(h);
        }
        e.dwSize = sizeof(e);
    } while (g_priority.count < 16 && Thread32Next(list,&e));
    CloseHandle(list);
}
static void TravelPriority(bool enable, DWORD now) {
    if (enable && !g_adjusting) {
        g_priority = {};
        g_travelStart = now;
        g_travelScanAt = now - 1000u;
        g_adjusting = true;
    }
    if (enable && now-g_travelScanAt >= 1000u && g_priority.count < 16) {
        g_travelScanAt = now;
        ScanGameLoaders();
    }
    if (!enable && g_adjusting) {
        g_priority.restore();
        g_adjusting = false;
        Log("travel: interval %lu ms, eligible loaders raised to normal=%u, restore failures=%u",
            now-g_travelStart,g_priority.changed,g_priority.restoreFailed);
    }
}
static void TravelStop() {
    TravelPriority(false,GetTickCount());
    g_transition = {};
    g_measuring = false;
}
static void ObserveTravel(DWORD now, bool automatic) {
    if (!g_transition.due(now)) return;
    IO_COUNTERS io = {};
    if (!GetProcessIoCounters(GetCurrentProcess(),&io)) {
        g_transition.sampled = false;
        g_transition.window = {};
        if (automatic) TravelPriority(false,now);
        return;
    }
    const bool active = g_transition.record(now,!PlayRecent(),g_poolMode != 14,io.ReadTransferCount);
    if (automatic) TravelPriority(active,now);
}
static void TravelManual(DWORD now, bool pressed) {
    static DWORD begin = 0;
    if (!g_measuring) {
        if (!pressed) return;
        if (g_trials.run == 6) g_trials = {};
        begin = now;
        g_measuring = true;
        g_transition = {};
        ObserveTravel(now,false);
        TravelPriority(g_trials.assisted(),now);
        Card(g_trials.assisted() ? "TRAVEL B" : "TRAVEL A", "Press F5 on arrival",0,0,1700);
        return;
    }
    const DWORD elapsed = now-begin;
    ObserveTravel(now,false);
    // The stopwatch can run longer than the bounded priority change.
    TravelPriority(g_trials.assisted() && elapsed < 45000,now);
    if (!pressed && elapsed < 120000) return;
    const bool sensed = g_transition.detected;
    const uint64_t mib = g_transition.total / (1024u*1024u);
    TravelStop();
    const bool trial = g_trials.assisted();
    const unsigned changed = trial ? g_priority.changed : 0;
    if (!g_trials.record(elapsed,changed,sensed)) {
        Card("TRAVEL TEST","Run discarded. Press F5 to retry",0,0,2800);
        return;
    }
    char message[100];
    _snprintf_s(message,sizeof(message),_TRUNCATE,"%s %u/6   %.2f s   %u boosted",
        trial ? "B" : "A",g_trials.run,elapsed*0.001,changed);
    Log("travel: %s, read MiB=%llu, auto detected=%d",message,(unsigned long long)mib,(int)sensed);
    if (g_trials.run < 6) Card("TRAVEL TEST",message,0,0,4500);
    else {
        _snprintf_s(message,sizeof(message),_TRUNCATE,"A %.2fs  B %.2fs  %u/3 active  %u/6 auto",
            Travel::median(g_trials.a)*0.001,Travel::median(g_trials.b)*0.001,g_trials.matched,g_trials.detected);
        Log("travel: medians %s",message);
        Card("TRAVEL MEDIANS",message,0,0,10000);
    }
}
static void TravelTick(bool focus) {
    if (!g_travelMode) return;
    static bool down = false;
    const DWORD now = GetTickCount();
    const bool enabled = focus && !g_drive && !g_tfBusy && !g_transformed;
    const bool was = down;
    down = g_travelMode == 1 && focus && (GetAsyncKeyState(g_travelKey) & 0x8000);
    if (!enabled) { TravelStop(); return; }
    if (g_travelMode == 1) { TravelManual(now,down && !was); return; }

    ObserveTravel(now,true);
}
