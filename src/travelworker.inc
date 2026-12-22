// Worker-only travel loop. The production OS adapters live in travel.inc.
static Travel::NormalPriority<GameLoaders> g_priority;
static Travel::Timer<TravelClock> g_travelTimer;
static Travel::ReadMonitor g_transition;
static Travel::ScoutGap g_scoutGap;
static Travel::Trials g_trials;
static bool g_adjusting = false, g_measuring = false;
static DWORD g_travelStart = 0, g_travelScanAt = 0;
static uint64_t g_cpuStart[Travel::NormalPriority<GameLoaders>::capacity] = {};
static uint64_t g_bytesBefore = 0, g_copiesBefore = 0;
static unsigned g_travelCause = Travel::Quiet;
static void TravelPriority(bool enable, DWORD now) {
    if (enable && !g_adjusting) {
        g_priority = {};
        g_travelStart = now;
        g_travelScanAt = now - 1000u;
        g_bytesBefore = g_transition.total;
        g_copiesBefore = g_transition.copyTotal;
        g_travelCause = Travel::Quiet;
        g_adjusting = true;
        if (!g_travelTimer.held) {
            g_travelTimer = {};
            g_travelTimer.start(g_timerAssist);
        }
    }
    if (enable) g_travelCause |= g_transition.window.reason;
    if (enable && now - g_travelScanAt >= 1000u && g_priority.count < g_priority.capacity) {
        g_travelScanAt = now;
        const unsigned previous = g_priority.count;
        g_priority.beginScan();
        ScanGameLoaders(g_priority);
        for (unsigned i = previous; i < g_priority.count; ++i)
            g_cpuStart[i] = LoaderCPU(g_priority.saved[i].thread);
    }
    if (!enable && g_adjusting) {
        uint64_t cpu = 0;
        unsigned observed = 0;
        for (unsigned i = 0; i < g_priority.count; ++i) {
            const uint64_t end = LoaderCPU(g_priority.saved[i].thread);
            if (g_cpuStart[i] && end >= g_cpuStart[i]) {
                cpu += end - g_cpuStart[i];
                ++observed;
            }
        }
        g_priority.restore();
        g_travelTimer.stop();
        g_adjusting = false;
        Log("travel: interval %lu ms, source=%s, named peak=%u, raised=%u, capacity skips=%u, failed=%u, "
            "restore failures=%u",
            now - g_travelStart, g_travelMode == 1 ? "manual" : Travel::source(g_travelCause),
            g_priority.peak, g_priority.changed, g_priority.skipped, g_priority.failed,
            g_priority.restoreFailed);
        Log("travel: during assistance read MiB=%llu, copy submits=%s%llu, raised loader CPU ms=%llu (%u "
            "timed), Sleep(1) us=%u/%u, timer helped=%d, request/restore failures=%d/%d",
            (unsigned long long)((g_transition.total - g_bytesBefore) >> 20),
            g_transition.copyObserved ? "" : "unknown/",
            (unsigned long long)(g_transition.copyTotal - g_copiesBefore), (unsigned long long)(cpu / 10000),
            observed, g_travelTimer.before, g_travelTimer.after, (int)g_travelTimer.improved,
            (int)g_travelTimer.requestFailed, (int)g_travelTimer.restoreFailed);
    }
}
static void TravelStop() {
    TravelPriority(false, GetTickCount());
    if (g_travelTimer.held) g_travelTimer.stop();
    g_transition = {};
    g_scoutGap = {};
    g_measuring = false;
}
static void ObserveTravel(DWORD now, bool automatic) {
    if (!g_transition.due(now)) return;
    IO_COUNTERS io = {};
    if (!GetProcessIoCounters(GetCurrentProcess(), &io)) {
        g_transition.sampled = false;
        g_transition.window.active = false;
        g_scoutGap = {};
        if (automatic) TravelPriority(false, now);
        return;
    }
    bool known = false;
    const uint32_t copies = g_queues.submissions((int)D3D12_COMMAND_LIST_TYPE_COPY, known);
    Transfer::Sample scout = {};
    const bool gap = !PlayRecent() || !g_scoutView.read(scout);
    const bool eligible = g_poolMode != 14;
    const bool active = g_transition.record(now, gap, eligible, io.ReadTransferCount, copies, known);
    if (automatic) {
        TravelPriority(active, now);
        const bool applied = active && (g_priority.changed || g_travelTimer.improved);
        if (g_scoutGap.frame(now, gap, eligible, applied))
            Log("travel: estimated Scout gap %.2f s, assistance applied=%d (use F5 in Mode 1 for screen "
                "times)",
                g_scoutGap.duration * 0.001, (int)g_scoutGap.helped);
    }
}
static void TravelManual(DWORD now, bool pressed) {
    static DWORD begin = 0;
    if (!g_measuring) {
        if (!pressed) return;
        if (g_trials.run == 6) g_trials = {};
        begin = now;
        g_measuring = true;
        g_transition = {};
        ObserveTravel(now, false);
        TravelPriority(g_trials.assisted(), now);
        Card(g_trials.assisted() ? "TRAVEL B" : "TRAVEL A", "Press F5 on arrival", 0, 0, 1700);
        return;
    }
    const DWORD elapsed = now - begin;
    ObserveTravel(now, false);
    // The stopwatch can run longer than the bounded priority change.
    TravelPriority(g_trials.assisted() && elapsed < 45000, now);
    if (!pressed && elapsed < 120000) return;
    const bool sensed = g_transition.detected;
    const uint64_t mib = g_transition.total / (1024u * 1024u);
    const uint64_t submits = g_transition.copyTotal;
    const bool known = g_transition.copyObserved;
    TravelStop();
    const bool trial = g_trials.assisted();
    const unsigned changed = trial ? g_priority.changed : 0;
    const bool timer = trial && g_travelTimer.improved;
    if (!g_trials.record(elapsed, changed || timer, sensed)) {
        Card("TRAVEL TEST", "Run discarded. Press F5 to retry", 0, 0, 2800);
        return;
    }
    char message[100];
    _snprintf_s(message, sizeof(message), _TRUNCATE, "%s %u/6   %.2f s   %u boosted%s", trial ? "B" : "A",
                g_trials.run, elapsed * 0.001, changed, timer ? " + timer" : "");
    Log("travel: %s, read MiB=%llu, copy submits=%s%llu, auto detected=%d", message, (unsigned long long)mib,
        known ? "" : "unknown/", (unsigned long long)submits, (int)sensed);
    if (g_trials.run == 2) {
        _snprintf_s(message, sizeof(message), _TRUNCATE, "First pair   A %.2fs   B %.2fs   %s",
                    g_trials.a[0] * 0.001, g_trials.b[0] * 0.001, g_trials.matched ? "active" : "no change");
        Log("travel: %s (one pair, repeat for medians)", message);
    }
    if (g_trials.run < 6)
        Card("TRAVEL TEST", message, 0, 0, 4500);
    else {
        _snprintf_s(message, sizeof(message), _TRUNCATE, "A %.2fs  B %.2fs  %u/3 active  %u/6 auto",
                    Travel::median(g_trials.a) * 0.001, Travel::median(g_trials.b) * 0.001, g_trials.matched,
                    g_trials.detected);
        Log("travel: medians %s", message);
        Card("TRAVEL MEDIANS", message, 0, 0, 10000);
    }
}
static void TravelTick(bool focus) {
    if (!g_travelMode) return;
    static bool down = false;
    const DWORD now = GetTickCount();
    const bool enabled = focus && !g_drive && !g_tfBusy && !g_transformed;
    const bool was = down;
    down = g_travelKey && (GetAsyncKeyState(g_travelKey) & 0x8000);
    if (!enabled) {
        TravelStop();
        return;
    }
    const bool pressed = down && !was;
    // F5 is also a temporary override in automatic mode. Restore any
    // previous automatic adjustments before starting a baseline.
    if (g_travelMode == 1 || g_measuring || pressed) {
        if (pressed && !g_measuring) TravelStop();
        TravelManual(now, pressed);
        return;
    }

    ObserveTravel(now, true);
}
