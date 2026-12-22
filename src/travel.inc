// Optional Windows PC travel experiment. Worker only. No game addresses,
// affinity changes, file prefetch, external processes or GPU work.
// The public loader names are also documented by the AOT3 VRAM Pool Fix.
#include <tlhelp32.h>
#include <timeapi.h>
#pragma comment(lib,"winmm.lib")
#include "travel.h"
static int g_travelMode = 0; // 0 off, 1 six manual measurements, 2 during inferred loads
static int g_travelKey = VK_F5;
static bool g_timerAssist = true;

struct TravelClock {
    static bool supported() {
        // timeBeginPeriod is system-wide before Windows 10 2004. Never
        // request it there, or when we cannot establish the actual build.
        using Version = LONG (WINAPI*)(OSVERSIONINFOW*);
        const auto version = (Version)GetProcAddress(GetModuleHandleW(L"ntdll.dll"),"RtlGetVersion");
        OSVERSIONINFOW os = {};
        os.dwOSVersionInfoSize = sizeof(os);
        return version && version(&os) == 0 && os.dwMajorVersion >= 10 && os.dwBuildNumber >= 19041;
    }
    static uint32_t sleepUs() {
        LARGE_INTEGER start, finish, rate;
        if (!QueryPerformanceFrequency(&rate) || rate.QuadPart <= 0 || !QueryPerformanceCounter(&start))
            return 0;
        Sleep(1);
        if (!QueryPerformanceCounter(&finish)) return 0;
        const LONGLONG us = (finish.QuadPart-start.QuadPart)*1000000 / rate.QuadPart;
        return us > 0 && us < 50000 ? (uint32_t)us : 0;
    }
    static bool begin() { return timeBeginPeriod(1) == TIMERR_NOERROR; }
    static bool end() { return timeEndPeriod(1) == TIMERR_NOERROR; }
};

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
static uint64_t LoaderCPU(HANDLE h) {
    FILETIME start, finish, kernel, user;
    if (!GetThreadTimes(h,&start,&finish,&kernel,&user)) return 0;
    return (((uint64_t)kernel.dwHighDateTime + user.dwHighDateTime)<<32) +
           (uint64_t)kernel.dwLowDateTime + user.dwLowDateTime + 1;
}
static void ScanGameLoaders(Travel::NormalPriority<GameLoaders>& group) {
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
            group.consider(h);
        }
        e.dwSize = sizeof(e);
    } while (Thread32Next(list,&e));
    CloseHandle(list);
}
#include "travelworker.inc"
