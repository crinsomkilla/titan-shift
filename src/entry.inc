// One current Scout observation and one staged body. The game publishes
// observations without blocking. The worker never iterates the actor pool.
struct ActorView {
    SRWLOCK lock = SRWLOCK_INIT;
    Transfer::Sample sample = {};
    void clear() {
        AcquireSRWLockExclusive(&lock);
        sample = {};
        ReleaseSRWLockExclusive(&lock);
    }
    void publish(Transfer::Sample next, bool scout) {
        if (!TryAcquireSRWLockExclusive(&lock)) return;
        if (scout) next.moving = Transfer::inMotion(sample,next);
        sample = next;
        ReleaseSRWLockExclusive(&lock);
    }
    bool read(Transfer::Sample& out, bool worker = true) {
        if (worker) AcquireSRWLockShared(&lock);
        else if (!TryAcquireSRWLockShared(&lock)) return false;
        out = sample;
        ReleaseSRWLockShared(&lock);
        return out.fresh(GetTickCount(),WorldId());
    }
};
static ActorView g_scoutView, g_bodyView;
static volatile DWORD g_playFrame = 0;
static volatile LONG g_stablePlay = 0;
static volatile LONG g_floorRequest = 0, g_floorReply = 0;
static volatile float g_floorDist = -1.f;
static volatile DWORD g_enterAt = 0;
static volatile LONG g_enterLock = 0, g_realign = 0, g_slotChanged = 0;
static float FloorBelow(const float* pos);
static bool HasBody(uint8_t* ch);
// Missing frames alone cannot cancel an in-progress shift. A long allocation
// may stall this very tick. Demand fresh samples when accepting a handoff.
static bool ShiftAreaLive() {
    return g_playFrame != 0 && g_ownedScout.world == WorldId();
}
static bool PlayRecent() {
    const DWORD last = g_playFrame;
    return last && GetTickCount() - last < 350;
}
static bool CurrentScout(Transfer::Sample& copy, bool worker = true) {
    return PlayRecent() && g_scoutView.read(copy,worker) && copy.id.same(g_ownedScout);
}
static bool Staging() {
    return g_enterLock && g_tfBusy && !g_drive && g_ownedScout.world == WorldId() &&
        PlayRecent() && GetTickCount() - g_enterAt < 850;
}
static bool ReadActorSample(uint8_t* ch, Transfer::Sample& s) {
    s.id = Identity(ch);
    if (!s.id.ch || !s.id.pool || !*(uint32_t*)(ch+0xc8) || (*(uint64_t*)(ch+0x90) >> 63)) return false;
    s.controller = *(uint8_t**)(ch+0xb00);
    if (!s.controller || *(uintptr_t*)s.controller != g_base+kRvaControllerVt) return false;
    s.controllerType = *(uint16_t*)(s.controller+0x36);
    s.at = GetTickCount();
    memcpy(s.pos,ch+0x60,sizeof(s.pos));
    memcpy(s.face,ch+0x70,sizeof(s.face));
    return true;
}

// Only the Scout and the new body are sampled. Keep raycasts off the
// ordinary frame path, and leave a moving player in control while loading.
static void CaptureActor(uint8_t* ch, bool scout) {
    __try {
        Transfer::Sample sample = {};
        if (!ReadActorSample(ch,sample)) return;
        if (scout) {
            if (ch[0x20b] > 1) return;
            g_scoutView.publish(sample,true);
            const LONG request = g_floorRequest;
            if (g_tfBusy && request != g_floorReply && sample.id.same(g_ownedScout)) {
                g_floorDist = FloorBelow(sample.pos);
                InterlockedExchange(&g_floorReply,request);
            }
        } else if (!sample.id.same(g_ownedForm)) {
            if (g_ownedForm.world == WorldId() && !InterlockedExchange(&g_slotChanged,1))
                CombatLog("shift: form changed after creation, type/index %u/%u became %u/%u",
                    (unsigned)g_ownedForm.type,(unsigned)g_ownedForm.index,
                    (unsigned)sample.id.type,(unsigned)sample.id.index);
        } else if (HasBody(ch) && ShiftAreaLive()) {
            if (g_realign && InterlockedExchange(&g_realign,0)) {
                // Momentum may have carried the Scout away while the body
                // streamed in. Move our own new body at most once, to fresh
                // terrain, before it can become the camera target.
                Transfer::Sample scout = {};
                if (!CurrentScout(scout,false)) { InterlockedExchange(&g_realign,1); return; }
                const float dx = scout.pos[0]-sample.pos[0], dz = scout.pos[2]-sample.pos[2];
                const float distance2 = dx*dx + dz*dz;
                if (distance2 > 350.f*350.f && distance2 < 8000.f*8000.f) {
                    Transfer::Placement to;
                    if (!Transfer::place(scout,FloorBelow(scout.pos),to)) {
                        InterlockedExchange(&g_realign,1);
                        return;
                    }
                    const float target[] = {to.x,to.y,to.z};
                    if (!ApplyMove(ch,target)) InterlockedExchange(&g_realign,1);
                    return; // wait for the move to appear in the next update
                }
            }
            g_bodyView.publish(sample,false);
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {}
}

static bool ReadFloor(Transfer::Sample& scout, float& distance) {
    const LONG request = InterlockedIncrement(&g_floorRequest);
    const DWORD start = GetTickCount();
    while (g_floorReply != request && GetTickCount() - start < 1000 && ShiftAreaLive()) Sleep(4);
    if (g_floorReply != request || !CurrentScout(scout)) return false;
    distance = g_floorDist;
    return true;
}
