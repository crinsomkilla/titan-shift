// Requests cross character updates and occasionally threads. Publish complete
// identities, never an unqualified character address. The game never waits on
// the worker or a competing character job.
#include "transfer.h"
static volatile LONG g_worldId = 1;
static uint32_t WorldId() { return (uint32_t)g_worldId; }
static DWORD CombatNow();
static void CombatLog(const char* fmt, ...);
static Transfer::Actor Identity(uint8_t* ch) {
    __try {
        if (ch && *(uintptr_t*)(ch+0x8d0) == g_base + kRvaComponentVt)
            return {ch, *(void**)(ch+0xae0), WorldId(), *(uint16_t*)(ch+0x44), *(uint16_t*)(ch+0xb48)};
    } __except (EXCEPTION_EXECUTE_HANDLER) {}
    return {};
}
static Transfer::Actor g_ownedForm = {}, g_ownedScout = {};
static bool LiveScout(const Transfer::Actor& who) {
    __try { return who.same(Identity(who.ch)) && (*(uint64_t*)(who.ch+0x90) & 2) != 0; }
    __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
}
template<unsigned N, unsigned Lifetime> struct ActorQueue {
    SRWLOCK lock = SRWLOCK_INIT;
    Transfer::Pending<N> queue;
    volatile LONG active = 0;
    bool post(const Transfer::Job& job, bool worker = false) {
        if (worker) AcquireSRWLockExclusive(&lock);
        else if (!TryAcquireSRWLockExclusive(&lock)) return false;
        const bool ok = job.who.world == WorldId() && queue.add(job,Lifetime);
        InterlockedExchange(&active, (LONG)queue.count);
        ReleaseSRWLockExclusive(&lock);
        return ok;
    }
    bool take(uint8_t* ch, Transfer::Job& job, bool gameplay = false) {
        if (!active) return false;
        const Transfer::Actor current = Identity(ch);
        if (!current.ch || !TryAcquireSRWLockExclusive(&lock)) return false;
        const bool ok = queue.take(current,gameplay ? CombatNow() : GetTickCount(),Lifetime,job);
        InterlockedExchange(&active, (LONG)queue.count);
        ReleaseSRWLockExclusive(&lock);
        return ok;
    }
};
static ActorQueue<16, 1000> g_die;
static ActorQueue<8, 2000> g_despawn;
static ActorQueue<64, 8000> g_credit;

// The game can replace the controller mid-shift. Keep the most recent
// observation for a short cleanup request, never for controlling the form.
static SRWLOCK g_cleanupLock = SRWLOCK_INIT;
static Transfer::Job g_cleanupStamp = {};
static void TrackForm(uint8_t* ch) {
    const auto id = Identity(ch);
    if (!g_ownedForm.same(id)) return;
    __try {
        uint8_t* ctl = *(uint8_t**)(ch+0xb00);
        if (!ctl || *(uintptr_t*)ctl != g_base+kRvaControllerVt) return;
        uint8_t* rec = *(uint8_t**)(ctl+0x2f0);
        if (!TryAcquireSRWLockExclusive(&g_cleanupLock)) return;
        g_cleanupStamp = {id,0,ctl,rec,{}};
        ReleaseSRWLockExclusive(&g_cleanupLock);
    } __except (EXCEPTION_EXECUTE_HANDLER) {}
}
static void RequestDespawn(const Transfer::Actor& actor) { // worker only
    if (!actor.ch || actor.world != WorldId()) return;
    AcquireSRWLockShared(&g_cleanupLock);
    Transfer::Job job = g_cleanupStamp;
    ReleaseSRWLockShared(&g_cleanupLock);
    if (!job.who.same(actor)) job = {actor,0,nullptr,nullptr,{}}; // no controller appeared
    job.when = CombatNow(); // paused time must not consume the request
    if (!g_despawn.post(job,true))
        CombatLog("cleanup skipped: stale, duplicate or full queue for type %u",(unsigned)actor.type);
}
static void RemoveHere(const Transfer::Actor& actor) { // game thread only
    __try {
        if (actor.same(Identity(actor.ch)) && !(*(uint64_t*)(actor.ch+0x90) & 2))
            InterlockedOr64((volatile LONG64*)(actor.ch+0x90), (LONG64)0x8000000000000000ull);
    } __except (EXCEPTION_EXECUTE_HANDLER) {}
}
static void DespawnTick(uint8_t* ch) {
    Transfer::Job job;
    if (!g_despawn.take(ch,job,true)) return;
    __try {
        uint8_t* ctl = *(uint8_t**)(ch+0xb00);
        if ((job.controller && ctl != job.controller) ||
            (job.record && (!ctl || *(uint8_t**)(ctl+0x2f0) != job.record))) {
            CombatLog("cleanup skipped: form controller or record changed");
            return;
        }
        RemoveHere(job.who);
    } __except (EXCEPTION_EXECUTE_HANDLER) {}
}
