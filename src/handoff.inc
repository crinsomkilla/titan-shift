// Worker-side handoff. A delay in streaming may make the latest observation
// stale. Allow the next game update to publish one, up to each stage's
// deadline. Never take control or spend a charge using stale data.
static bool WaitForSpawn() {
    InterlockedExchange(&g_spawnState,1);
    const DWORD start = GetTickCount();
    while (g_spawnState != 2 && GetTickCount()-start < 3000 && (!g_shiftSpawn || ShiftAreaLive())) Sleep(5);
    if (InterlockedCompareExchange(&g_spawnState,0,1) == 1) return false;
    if (InterlockedCompareExchange(&g_spawnState,4,3) == 3) return false;
    return InterlockedCompareExchange(&g_spawnState,0,2) == 2;
}
static bool GroundForShift(Transfer::Sample& scout, float& floor) {
    const DWORD start = GetTickCount();
    bool told = false;
    do {
        if (!ReadFloor(scout,floor)) return false;
        Transfer::Placement place;
        if (Transfer::place(scout,floor,place)) return true;
        if (!told) {
            Card("SHIFT QUEUED", "Waiting for ground below you", 0, 0, 2300);
            told = true;
        }
        Sleep(60);
    } while (GetTickCount()-start < 2200 && !g_sceneCut);
    return false;
}

static bool MakeBody(const ShifterDef& me) {
    if (g_spawnState || !g_poolHooked || !g_inputHooked) return false;
    g_spawned = nullptr;
    g_ownedForm = {};
    AcquireSRWLockExclusive(&g_cleanupLock);
    g_cleanupStamp = {};
    ReleaseSRWLockExclusive(&g_cleanupLock);
    g_bodyView.clear();
    InterlockedExchange(&g_slotChanged,0);
    g_shiftSpawn = true;
    g_spawnType = (uint16_t)me.type;
    g_birthGroup = (uint16_t)NativeGroup(me.type);
    g_spawnPool = g_ownedScout.pool;
    InterlockedExchange(&g_realign,1);
    if (!WaitForSpawn()) { Log("shift: spawn expired or area changed"); return false; }
    if (!g_spawned || g_stage != 5) {
        InvalidateForm();
        Log("shift: spawn failed at stage %d (%s)",g_stage,g_spawnWhy);
        return false;
    }
    const DWORD start = GetTickCount();
    while (ShiftAreaLive() && !g_sceneCut && GetTickCount()-start < 3000) {
        Transfer::Sample form, scout;
        if (g_bodyView.read(form) && form.id.same(g_ownedForm) && CurrentScout(scout) &&
            Transfer::closeEnough(scout,form)) return true;
        Sleep(6);
    }
    Log("shift: no visible, controllable body close to the Scout after %lu ms",GetTickCount()-start);
    InvalidateForm(); // request the assets afresh before the next attempt
    return false;
}

static bool TakeControl(const ShifterDef& me) {
    g_tfEren = g_spawned;
    InterlockedExchange(&g_hideDepth,g_hideDefault);
    g_parkOff[0] = g_parkOff[1] = 0.f;
    g_trailN = g_trailHead = 0;
    g_trailPrevY = 1e9f;
    g_hpFor = nullptr; g_hpRevertReq = 0; g_bUntil = 0;
    g_camH = me.camH;
    DriveOn();
    const DWORD start = GetTickCount();
    while (g_drive && ShiftAreaLive() && !g_sceneCut &&
           GetTickCount()-start < 1500) {
        if (PlayRecent() && Transfer::controlled(g_driveFrames,g_scoutTeamSaved,g_savedTeam,g_drivePin != 0,
                                 g_pinReady != 0,GetTickCount()-g_drivenAt)) {
            if (!g_shift.enter(BaseOf(me.type) == 700)) return false;
            InterlockedExchange(&g_transformed,1);
            return true;
        }
        Sleep(5);
    }
    Log("shift: failed first control frame (%ld driven, %ld faults)",g_driveFrames,g_inputFaults);
    return false;
}
