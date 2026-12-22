// Config values in [Shifting] override the old Cooldown setting. Keep an
// intentional custom cooldown when upgrading from the original 8 s default.
static void ShiftLoad(const char* ini) {
    auto setting = [&](const char* key, int def, int low, int high) {
        return ModSetting("Shifting", key, def, low, high, ini);
    };
    const int old = (std::min)(120, (std::max)(0, (int)GetPrivateProfileIntA("TitanShift", "Cooldown", 8, ini)));
    // v1 wrote the 30 s default into every player's INI. Migrate it once.
    // Afterwards even an explicitly restored 30 s is a custom choice.
    const int version = GetPrivateProfileIntA("Shifting", "DurationVersion", 1, ini);
    const int saved = setting("DurationSeconds", g_shift.duration, 1, 3600);
    g_shift.duration = ShiftBudget::durationSetting(saved, version);
    if (version < 2) {
        if (saved != g_shift.duration
            && !WritePrivateProfileStringA("Shifting", "DurationSeconds", "90", ini))
            Log("shifting: using 90 seconds but could not save the duration");
        else if (!WritePrivateProfileStringA("Shifting", "DurationVersion", "2", ini))
            Log("shifting: could not save the duration version");
    }
    g_shift.capacity = setting("MaxCharges", 2, 1, 20);
    g_shift.recharge = setting("RechargeSeconds", 60, 1, 3600);
    g_shift.normal = setting("CooldownSeconds", old == 8 ? 30 : old, 0, 3600);
    g_shift.knockout = setting("KnockoutSeconds", 60, 0, 3600);
    g_shift.colossal = setting("ColossalCooldownSeconds", 90, 0, 3600);
    g_shift.colossalKnockout = setting("ColossalKnockoutSeconds", 120, 0, 3600);
    g_exitSeconds = setting("ExitProtectionSeconds", 4, 0, 15);
    g_colossalExitSeconds = setting("ColossalExitProtectionSeconds", 6, 0, 15);
    g_scoutRegenPercent = setting("ScoutRegenPercent", 1, 0, 10);
    g_colossalCollapse = setting("ColossalCollapse", 0, 0, 1);
    g_shift.reset();
    Log("recovery: shield normal/Colossal %d/%d s, Scout regen %d%%/s, Colossal collapse %d",
        g_exitSeconds,g_colossalExitSeconds,g_scoutRegenPercent,g_colossalCollapse);
    Log("shifting: %d s, %d charges, recharge %d s, recovery normal/KO %d/%d s, Colossal %d/%d s",
        g_shift.duration, g_shift.capacity, g_shift.recharge, g_shift.normal, g_shift.knockout,
        g_shift.colossal, g_shift.colossalKnockout);
}

// Only the worker and the controls panel exchange this snapshot. The game
// thread only publishes its clock and never waits for the UI.
struct ShiftHud {
    int form, charges, capacity, time, next, health, shield;
};
static SRWLOCK g_shiftLock = SRWLOCK_INIT;
static ShiftHud g_shiftHud = {};
static ShiftHud ReadShiftHud() {
    AcquireSRWLockShared(&g_shiftLock);
    const ShiftHud hud = g_shiftHud;
    ReleaseSRWLockShared(&g_shiftLock);
    return hud;
}

static void ShiftTick() {
    static DWORD last = 0;
    static LONG mission = 0;
    const LONG current = CombatMission();
    const DWORD now = CombatNow();
    if (current != mission && !g_transformed) {
        mission = current;
        g_shift.reset();
        last = now;
        Log("shifting: mission %ld, charges refilled", (long)mission);
    }
    const int warning = g_shift.advance(g_shift.shifted && !g_driveFrames ? 0 : now - last);
    last = now;
    const LONG stagger = InterlockedExchange(&g_staggerNotice, 0);
    if (stagger && g_transformed && !g_tfBusy && !g_hpRevertReq)
        Card(stagger == 700 ? "OVERWHELMED" : "STAGGERED",
            stagger == 700 ? "Open to follow-up attacks" : "Recovering balance", 0, 0, 900);
    if (warning && !g_hpRevertReq)
        Card("SHIFT ENDING", warning == 10 ? "10 seconds left" : "5 seconds left", 0, 0, 1100);

    const int health = g_hpOn && g_shift.shifted ? (int)(100.f * g_hpFrac + 0.5f) : -1;
    const ShiftHud hud = {
        g_shift.shifted ? (int)g_driveType : 0, g_shift.charges, g_shift.capacity,
        g_shift.shifted ? ShiftBudget::seconds(g_shift.remaining) : g_shift.waitSeconds(),
        g_shift.shifted ? 0 : ShiftBudget::seconds(g_shift.nextCharge()), health,
        g_shift.shifted ? 0 : ShiftBudget::seconds((uint32_t)g_recovery.left)
    };
    AcquireSRWLockExclusive(&g_shiftLock);
    g_shiftHud = hud;
    ReleaseSRWLockExclusive(&g_shiftLock);
}

static void ShiftLeave(bool knockedOut) {
    g_shift.leave(knockedOut);
    Log("shifting: %s, %d/%d charges, can shift again in %d s",
        knockedOut ? "knocked out" : "reverted", g_shift.charges, g_shift.capacity, g_shift.waitSeconds());
}
