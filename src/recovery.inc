// The active character is now the Scout. Reuse the existing, version-checked
// incoming hit filter in its damage-blocking mode. Nothing needs to keep the
// player asleep, hidden or on the Titans' team. No new game addresses.
static int g_exitSeconds = 4, g_colossalExitSeconds = 6, g_colossalCollapse = 0;
static bool LeaveBody(int type) { return BaseOf(type) != 700 || g_colossalCollapse != 0; }

struct ScoutRecovery {
    SRWLOCK lock = SRWLOCK_INIT;
    Transfer::Actor who = {};
    volatile LONG left = 0; // active milliseconds, also read by the HUD
    DWORD started = 0, duration = 0;
    uint8_t *bound = nullptr, *record = nullptr;
    float floor = 0.f;
    uint32_t shown = 0;
    bool drain = false;
    unsigned corrections = 0;
    uint32_t firstHit = 0;

    // Serialize the existing hit slots with the worker's handoff. A late
    // Titan frame must not overwrite the Scout's controller or its shield.
    void drivingHit(uint8_t* form, uint8_t* scout) {
        if (!g_hit || !g_hitHooked || !TryAcquireSRWLockExclusive(&lock)) return;
        if (g_drive && !left) {
            g_hit->poise = g_hpOn ? 0 : 1;
            if (form) g_hit->form = form;
            if (scout) g_hit->scout = scout;
        }
        ReleaseSRWLockExclusive(&lock);
    }
    void clearDrivingHit() {
        if (!g_hit || !TryAcquireSRWLockExclusive(&lock)) return;
        if (!left) {
            g_hit->form = g_hit->scout = nullptr;
            g_hit->poise = 0;
        }
        ReleaseSRWLockExclusive(&lock);
    }
    void bind(uint8_t* ctl) {
        if (bound != ctl) {
            bound = ctl;
            record = nullptr;
            drain = ctl != nullptr;
        }
        if (g_hit && g_hitHooked && (g_hit->form != ctl || g_hit->scout || g_hit->poise != (ctl ? 1 : 0))) {
            g_hit->poise = ctl ? 1 : 0;
            g_hit->form = ctl;
            g_hit->scout = nullptr;
        }
    }
    void end(const char* reason) {
        if (!left) return;
        if (g_hit && g_hitHooked && g_hit->form == bound) {
            g_hit->form = nullptr;
            g_hit->poise = 0;
        }
        CombatLog("recovery: %s after %lu ms, contacts=%u, HP corrections=%u",
            reason,CombatNow()-started,g_hit && g_hitHooked ? (uint32_t)g_hit->n-firstHit : 0u,corrections);
        who = {};
        bound = record = nullptr;
        InterlockedExchange(&left,0);
    }
    void cancel(bool worker) {
        if (worker) AcquireSRWLockExclusive(&lock);
        else if (!TryAcquireSRWLockExclusive(&lock)) return;
        end(worker ? "next shift or unload" : "area change");
        ReleaseSRWLockExclusive(&lock);
    }
    // The worker publishes this before DriveOff can release the Scout. Use
    // only the controller already validated by the parked Scout's game tick.
    void begin(const Transfer::Actor& scout, int type, uint8_t* parked) {
        AcquireSRWLockExclusive(&lock);
        end("replaced");
        const int seconds = BaseOf(type) == 700 ? g_colossalExitSeconds : g_exitSeconds;
        if (seconds > 0 && scout.ch && scout.pool && scout.world == WorldId()) {
            who = scout;
            started = CombatNow();
            duration = 1000u * seconds;
            firstHit = g_hit && g_hitHooked ? (uint32_t)g_hit->n : 0;
            corrections = 0;
            InterlockedExchange(&left,(LONG)duration);
            bind(g_hit && g_hit->scout == parked ? parked : nullptr);
            CombatLog("recovery: type=%d shield=%d s hit filter=%d",type,seconds,(int)g_hitHooked);
        }
        ReleaseSRWLockExclusive(&lock);
    }

    // On the game thread, use the usual current HP scale. Preserve positive
    // heals, ignore stale records and never bring a dead player back to life.
    void guardHp(uint8_t* ctl) {
        uint8_t* rec = *(uint8_t**)(ctl+0x2f0);
        uint32_t& visible = *(uint32_t*)(who.ch+0xc8);
        const uint32_t maximum = *(uint32_t*)(who.ch+0xd0);
        if (!rec || !visible || !maximum) return;
        float& current = *(float*)(rec+0x3c);
        const float full = *(float*)(rec+0x38);
        if (!(full > 0.f && full < 1.e12f)) return;
        if (current <= 0.f) { end("health record depleted"); return; }
        if (!(current <= full)) return;
        if (record != rec) {
            record = rec;
            floor = current;
            shown = visible;
        }
        if (floor > full) floor = full;
        if (shown > maximum) shown = maximum;
        if (current < floor) { current = floor; ++corrections; }
        else floor = current;
        if (visible < shown) visible = shown;
        else if (visible <= maximum) shown = visible;
    }
    // A null character is a pool tick. Expire even if character updates stop.
    void tick(uint8_t* ch, bool late = false) {
        if (!left || g_drive || !TryAcquireSRWLockExclusive(&lock)) return;
        if (!left || g_drive) { ReleaseSRWLockExclusive(&lock); return; }
        __try {
            const DWORD elapsed = CombatNow()-started;
            if (elapsed >= duration) end("expired");
            else if (who.world != WorldId() || (ch && ch != who.ch) || !LiveScout(who) ||
                     (*(uint64_t*)(who.ch+0x90) >> 63)) end("Scout changed");
            else if (!*(uint32_t*)(who.ch+0xc8)) end("displayed HP depleted");
            else {
                InterlockedExchange(&left,(LONG)(duration-elapsed));
                uint8_t* ctl = *(uint8_t**)(who.ch+0xb00);
                if (!ctl || *(uintptr_t*)ctl != g_base+kRvaControllerVt) bind(nullptr);
                else if (Dying(ctl)) end("death flag");
                else {
                    bind(ctl);
                    // Drain pre-exit contacts once. Leave normal inputs,
                    // movement and later non-damage interactions alone.
                    if (ch && !late && drain && (elapsed >= 250 || FeelNothing(ctl))) drain = false;
                    // Release can race the original update of the last
                    // parked frame. Never learn its inflated HP as a floor.
                    if (ch && !g_parkedHealth.who.same(who)) guardHp(ctl);
                }
            }
        } __except (EXCEPTION_EXECUTE_HANDLER) { end("unreadable Scout"); }
        ReleaseSRWLockExclusive(&lock);
    }
};
static ScoutRecovery g_recovery;

// The worker can retire g_ownedScout before the next pool update. Keep a
// separate game-thread stamp until the original team has been restored.
static Transfer::Actor g_teamScout = {};
static void ParkScoutTeam(uint8_t* ch) {
    g_teamScout = g_ownedScout;
    g_scoutTeamSaved = SetTeam(ch,1);
}
static void RestoreScoutTeam() {
    const LONG saved = InterlockedExchange(&g_scoutTeamSaved,-1);
    if (saved >= 0 && g_teamScout.world == WorldId() && LiveScout(g_teamScout)) SetTeam(g_teamScout.ch,saved);
    g_teamScout = {};
}
static void ScoutReturnTick(uint8_t* ch, bool late) {
    if (!g_drive && g_scoutTeamSaved >= 0) RestoreScoutTeam();
    g_recovery.tick(ch,late);
}

static void BeginScoutReturn(bool guard, uint8_t* parked) {
    // Publish the shield before the Scout's very first unparked frame.
    if (guard && g_transformed && !g_sceneCut)
        g_recovery.begin(g_ownedScout,g_ownedForm.type,parked);
    InterlockedExchange(&g_drive,0);
}
