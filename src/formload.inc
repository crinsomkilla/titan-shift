// The worker publishes a selected form. The game thread checks its own
// resource manager at most ten times a second. Both remain free between
// checks, including when the loader is busy with the campaign.
#include "formload.h"
static volatile LONG g_autoPreload = 1;
static Transfer::ShiftQueue g_queuedShift;
static SRWLOCK g_formLock = SRWLOCK_INIT;
static Transfer::FormRequest g_formRequest = {};
static Transfer::LoadResult g_formStatus = Transfer::LoadResult::Idle;
static volatile LONG g_formPending = 0;
static void CombatLog(const char* fmt, ...);

static Transfer::LoadResult FormStatus(const Transfer::Actor& scout) {
    AcquireSRWLockShared(&g_formLock);
    const int type = g_shifterType;
    const auto status = g_formRequest.matches(scout,type,NativeGroup(type))
        ? g_formStatus : Transfer::LoadResult::Idle;
    ReleaseSRWLockShared(&g_formLock);
    return status;
}
static void RequestForm(const Transfer::Actor& scout, bool manual) {
    using namespace Transfer;
    const int type = g_shifterType, group = NativeGroup(type);
    if (!scout.ch || scout.world != WorldId() || group == 101 || !g_poolHooked) return;
    const DWORD now = GetTickCount();
    AcquireSRWLockExclusive(&g_formLock);
    const bool same = g_formRequest.matches(scout,type,group);
    if (!same || g_formStatus == LoadResult::Idle || (g_formStatus == LoadResult::Failed &&
        (manual || now-g_formRequest.start > 60000u))) {
        g_formRequest = {scout,g_formRequest.token+1u,now,type,group};
        g_formStatus = LoadResult::Loading;
        InterlockedExchange(&g_formPending,1);
    }
    ReleaseSRWLockExclusive(&g_formLock);
}
static void InvalidateForm() {
    // Worker only. In-flight checks compare their original token.
    AcquireSRWLockExclusive(&g_formLock);
    ++g_formRequest.token;
    g_formStatus = Transfer::LoadResult::Idle;
    InterlockedExchange(&g_formPending,0);
    ReleaseSRWLockExclusive(&g_formLock);
}
static bool MotionReady(int group) {
    size_t count = 0;
    return BankLoaded(group) && BankNodes(group,&count) && count != 0;
}
// Streaming can evict a previously ready model between selecting and using it.
static bool Resident(uint16_t type, uint16_t group) {
    __try {
        uint8_t* rm = Manager();
        if (!rm || !MotionReady(group) || TypeGroup(type) != group) return false;
        const uint16_t profile = ProfileOfType(type);
        if (profile >= 0x83d) return false;
        const Entry e = FindEntry(*(uint8_t**)(rm+0x1b0),profile);
        return e.found && e.loaded && ModelsReady(profile) >= 1;
    } __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
}
static Transfer::LoadResult CheckForm(const Transfer::FormRequest& request, Transfer::LoadProgress& progress, DWORD now) {
    using namespace Transfer;
    if (now-request.start >= 45000u) return LoadResult::Failed;
    __try {
        uint8_t* rm = Manager();
        if (!rm || *(int*)(rm+0xa8) == 4 || (rm[0xb4] & 0x1a)) return LoadResult::Loading;
        const uint16_t type = (uint16_t)request.type, group = (uint16_t)request.group;
        const uint16_t profile = ProfileOfType(type);
        if (profile >= 0x83d) return LoadResult::Failed;
        const Entry entry = FindEntry(*(uint8_t**)(rm+0x1b0),profile);
        const bool bank = entry.found && entry.loaded && MotionReady(group) && TypeGroup(type) == group;
        if (progress.complete(now,bank,bank ? ModelsReady(profile) : 0)) return LoadResult::Ready;
        if (progress.requested) return LoadResult::Loading;
        g_natType = type; g_natGroup = group;
        DoNativeLoad(); // request and return, never resolve synchronously
        if (!g_natStage) return LoadResult::Loading;
        if (g_natStage != 5) return LoadResult::Failed;
        progress.requested = true;
        progress.foundBank = false;
        return LoadResult::Loading;
    } __except (EXCEPTION_EXECUTE_HANDLER) { return LoadResult::Failed; }
}
static void FormLoadTick(void* pool, DWORD now) {
    using namespace Transfer;
    if (!g_formPending || !g_stablePlay || g_drive || g_tfBusy ||
        !TryAcquireSRWLockShared(&g_formLock)) return;
    const FormRequest request = g_formRequest;
    const bool pending = g_formStatus == LoadResult::Loading;
    ReleaseSRWLockShared(&g_formLock);
    static LoadProgress progress;
    if (!pending || !progress.poll(request.token,now)) return;

    Sample scout;
    if (!g_scoutView.read(scout,false)) return;
    const bool same = request.matches(scout.id,g_shifterType,NativeGroup(g_shifterType)) && scout.id.pool == pool;
    const LoadResult result = same ? CheckForm(request,progress,now) : LoadResult::Idle;
    if (result == LoadResult::Loading || !TryAcquireSRWLockExclusive(&g_formLock)) return;
    if (g_formRequest.token == request.token) {
        g_formStatus = result;
        InterlockedExchange(&g_formPending,0);
        CombatLog("form load: type=%d result=%s request=%d time=%lu ms",request.type,
            result == LoadResult::Ready ? "ready" : result == LoadResult::Failed ? "failed" : "cancelled",
            (int)progress.requested,now-request.start);
    }
    ReleaseSRWLockExclusive(&g_formLock);
}
