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
    // v2.1 stopped looking after 16 matches. Keep a hard limit on handles,
    // but finish each scan so the log reveals whether the limit mattered.
    static constexpr unsigned capacity = 64;
    Saved saved[capacity] = {};
    unsigned count = 0, changed = 0, restoreFailed = 0;
    unsigned named = 0, peak = 0, skipped = 0, failed = 0;

    void beginScan() { named = 0; }
    void consider(Handle h) {
        if (!h) return;
        if (Api::belongsToGame(h) && Api::isLoader(h)) {
            if (++named > peak) peak = named;
            const int before = Api::priority(h);
            if (Api::low(before)) {
                for (unsigned i=0; i<count; ++i) {
                    if (Api::same(saved[i].thread,h)) { Api::close(h); return; }
                }
                if (count == capacity) { ++skipped; Api::close(h); return; }
                if (Api::priority(h) == before && Api::set(h,Api::normal)) {
                    saved[count++] = {h,before};
                    ++changed;
                    return;
                }
                ++failed;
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

// Inferred from a gameplay gap plus IO or D3D12 copy submissions. No GPU
// commands are read, blocked, reordered or combined.
enum Signal : unsigned { Quiet = 0, Reads = 1, Copies = 2 };
inline const char* source(unsigned flags) {
    return flags == (Reads | Copies) ? "reads+copies" :
           flags == Reads ? "reads" : flags == Copies ? "copies" : "none";
}
struct AutoWindow {
    uint32_t start = 0, lastBusy = 0;
    bool active = false, timedOut = false, started = false;
    unsigned reason = Quiet;
    bool frame(uint32_t now, bool gap, bool eligible, uint64_t bytes, uint32_t copies = 0) {
        if (!gap || !eligible) {
            active = timedOut = started = false;
            reason = Quiet;
            return false;
        }
        if (timedOut) return false;
        const unsigned busy = (bytes >= 4ull*1024*1024 ? Reads : Quiet) |
                              (copies >= 256 ? Copies : Quiet);
        if (busy) {
            if (!started) { started = true; start = now; }
            if (!active) { active = true; reason = Quiet; }
            reason |= busy;
            lastBusy = now;
        }
        if (started && now-start >= 45000) { timedOut = true; active = false; }
        if (active && now-lastBusy >= 3000) active = false;
        return active;
    }
};

// Remember the lead-in as the Scout stops updating. Reads spread across
// four samples can now trigger the same assistance as one large read.
// The same monitor runs in the manual comparison without changing A runs.
struct ReadMonitor {
    AutoWindow window;
    struct Part { uint32_t at; uint64_t read; uint32_t copies; };
    Part recent[4] = {};
    unsigned next = 0;
    uint32_t last = 0;
    uint64_t bytes = 0, total = 0, copyTotal = 0;
    uint32_t priorCopies = 0;
    bool sampled = false, detected = false, hasCopy = false, copyObserved = false;
    bool due(uint32_t now) const { return !sampled || now-last >= 250u; }
    bool record(uint32_t now, bool gap, bool eligible, uint64_t cumulative,
                uint32_t copies = 0, bool known = false) {
        const bool fresh = sampled && now-last < 1000u && cumulative >= bytes;
        const uint64_t delta = fresh ? cumulative-bytes : 0;
        const uint32_t submitted = sampled && hasCopy && known ? copies-priorCopies : 0;
        if (sampled && cumulative >= bytes) total += cumulative-bytes;
        copyTotal += submitted;
        hasCopy = known;
        copyObserved |= known;
        priorCopies = copies;
        last = now;
        bytes = cumulative;
        sampled = true;
        if (!fresh || !eligible) {
            for (Part& p : recent) p = {};
        } else {
            recent[next] = {now,delta,submitted};
            next = (next+1)%4;
        }
        uint64_t readBurst = 0;
        uint32_t copyBurst = 0;
        for (const Part& p : recent) {
            if (now-p.at >= 1000u) continue;
            readBurst += p.read;
            copyBurst += p.copies;
        }
        // A missing sample ends assistance but cannot reset a timed-out
        // window while the same uninterrupted gameplay gap continues.
        if (!fresh && gap && eligible) { window.active = false; return false; }
        const bool active = window.frame(now,gap,eligible,readBurst,copyBurst);
        detected |= active;
        return active;
    }
};

// A player-visible estimate for automatic mode. Count from a previously
// controllable Scout to the next one. Exclude title-screen startup, pauses,
// focus loss and long gaps spent away from gameplay. F5 is the stopwatch.
struct ScoutGap {
    uint32_t lastLive = 0, duration = 0;
    bool ready = false, waiting = false, helped = false;
    bool frame(uint32_t now, bool gap, bool eligible, bool assisted) {
        if (!eligible) { *this = {}; return false; }
        if (!gap) {
            const uint32_t elapsed = now-lastLive;
            const bool report = waiting && elapsed >= 1500u && elapsed < 120000u;
            waiting = false;
            ready = true;
            lastLive = now;
            if (report) duration = elapsed;
            return report;
        }
        if (ready) {
            if (!waiting) { waiting = true; helped = false; }
            helped |= assisted;
        }
        return false;
    }
};

inline uint32_t median(const uint32_t* p) {
    const uint32_t a = p[0], b = p[1], c = p[2];
    if ((a <= b && b <= c) || (c <= b && b <= a)) return b;
    if ((b <= a && a <= c) || (c <= a && a <= b)) return a;
    return c;
}

// Limit the multimedia timer request to Windows versions with per-process
// resolution. Only keep it while it measurably improves a coarse Sleep(1).
template<typename Clock> struct Timer {
    uint32_t before = 0, after = 0;
    bool held = false, improved = false, requestFailed = false, restoreFailed = false;
    static uint32_t probe() {
        uint32_t samples[3] = {Clock::sleepUs(),Clock::sleepUs(),Clock::sleepUs()};
        return median(samples);
    }
    void start(bool enable) {
        if (!enable || held || !Clock::supported()) return;
        before = probe();
        if (before < 4000) return;
        held = Clock::begin();
        if (!held) { requestFailed = true; return; }
        after = probe();
        improved = after && after < before && after < 4000;
        if (!improved) stop();
    }
    void stop() {
        if (held) {
            if (Clock::end()) held = false;
            else restoreFailed = true;
        }
    }
};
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
