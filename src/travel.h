#pragma once
#include <cstdint>
#include <cwchar>

namespace Travel {
// Only known asset loaders in this copy of AOT3 are eligible. A thread's
// Windows description is optional. Do nothing on an unrecognized build/name.
inline bool loader(const wchar_t* name) {
    if (!name) return false;
    if (std::wcscmp(name,L"AppDefaultResourceLoader") == 0) return true;
    const wchar_t prefix[] = L"KIDSTS[s1:ResourceLoad";
    const unsigned count = sizeof(prefix)/sizeof(prefix[0]) - 1;
    if (std::wcsncmp(name,prefix,count)) return false;
    const wchar_t next = name[count];
    return !next || next == L']' || next == L':' || next == L' ' ||
           next == L'_' || next == L'-' || (next >= L'0' && next <= L'9');
}

// API owns enumeration and OS constants. Keep the original handle open, so
// a newly created thread with a recycled numeric ID cannot be affected.
template<typename Api> struct NormalPriority {
    using Handle = typename Api::Handle;
    struct Saved { Handle thread; int before; };
    Saved saved[16] = {};
    unsigned count = 0, changed = 0, restoreFailed = 0;

    void consider(Handle h) {
        if (!h) return;
        if (count < 16 && Api::belongsToGame(h)) {
            const int before = Api::priority(h);
            if (Api::low(before) && Api::isLoader(h)) {
                for (unsigned i=0; i<count; ++i) {
                    if (Api::same(saved[i].thread,h)) { Api::close(h); return; }
                }
                if (Api::priority(h) == before && Api::set(h,Api::normal)) {
                    saved[count++] = {h,before};
                    ++changed;
                    return;
                }
            }
        }
        Api::close(h);
    }
    void restore() {
        while (count) {
            const Saved s = saved[--count];
            // Leave subsequent decisions by the game alone.
            if (Api::priority(s.thread) == Api::normal && !Api::set(s.thread,s.before))
                ++restoreFailed;
            Api::close(s.thread);
        }
    }
};

// Passage from an idle pool to heavy reads is an estimate, not an engine
// loading-screen event. Never act on a read burst during normal gameplay.
struct AutoWindow {
    uint32_t start = 0, lastBusy = 0;
    bool active = false, timedOut = false;
    bool frame(uint32_t now, bool gap, bool eligible, uint64_t bytes) {
        if (!gap || !eligible) {
            active = timedOut = false;
            return false;
        }
        if (timedOut) return false;
        if (bytes >= 4ull*1024*1024) {
            if (!active) { active = true; start = now; }
            lastBusy = now;
        }
        if (active && now-start >= 45000) { timedOut = true; active = false; }
        if (active && now-lastBusy >= 3000) active = false;
        return active;
    }
};

// Observe the same signal during the manual comparison. A useful manual
// priority change does not imply that automatic mode can spot this route.
struct ReadMonitor {
    AutoWindow window;
    uint32_t last = 0;
    uint64_t bytes = 0, total = 0;
    bool sampled = false, detected = false;
    bool due(uint32_t now) const { return !sampled || now-last >= 250u; }
    bool record(uint32_t now, bool gap, bool eligible, uint64_t cumulative) {
        const bool fresh = sampled && now-last < 1000u && cumulative >= bytes;
        const uint64_t delta = fresh ? cumulative-bytes : 0;
        if (sampled && cumulative >= bytes) total += cumulative-bytes;
        last = now;
        bytes = cumulative;
        sampled = true;
        const bool active = window.frame(now,gap,eligible && fresh,delta);
        detected |= active;
        return active;
    }
};

inline uint32_t median(const uint32_t* p) {
    const uint32_t a = p[0], b = p[1], c = p[2];
    if ((a <= b && b <= c) || (c <= b && b <= a)) return b;
    if ((b <= a && a <= c) || (c <= a && a <= b)) return a;
    return c;
}
struct Trials {
    // AB, BA, AB makes progressive file caching less likely to favor one side.
    unsigned run = 0, matched = 0, detected = 0;
    uint32_t a[3] = {}, b[3] = {};
    bool assisted() const { return run == 1 || run == 2 || run == 5; }
    bool record(uint32_t duration, unsigned changed, bool sensed) {
        if (run >= 6 || duration < 1000 || duration >= 120000) return false;
        if (assisted()) {
            b[run/2] = duration;
            if (changed) ++matched;
        } else a[run/2] = duration;
        if (sensed) ++detected;
        ++run;
        return true;
    }
};
} // namespace Travel
