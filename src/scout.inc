// Protect the parked Scout independently of the Titan's damageable gauge.
// Convert the temporary buffer back to ordinary HP exactly once on return.
static int g_scoutRegenPercent = 1;

struct ParkedHealth {
    Transfer::Actor who = {};
    uint8_t* record = nullptr;
    uint32_t hp = 0;
    float health = 0.f;
    DWORD parkedAt = 0, releasedAt = 0;
    bool returning = false;

    void restore(bool final = true) {
        if (!who.ch) return;
        if (!returning) { returning = true; releasedAt = CombatNow(); }
        __try {
            if (who.world == WorldId() && LiveScout(who) && !(*(uint64_t*)(who.ch+0x90) >> 63)) {
                uint8_t* ctl = *(uint8_t**)(who.ch+0xb00);
                uint8_t* rec = ctl && *(uintptr_t*)ctl == g_base+kRvaControllerVt
                    ? *(uint8_t**)(ctl+0x2f0) : nullptr;
                // A controller may be between updates. Do not accrue extra
                // healing while waiting for the original record to return.
                if (!rec && !final) return;
                if (rec && rec == record) {
                    float& current = *(float*)(rec+0x3c);
                    const float full = *(float*)(rec+0x38);
                    uint32_t& visible = *(uint32_t*)(who.ch+0xc8);
                    const uint32_t maximum = *(uint32_t*)(who.ch+0xd0);
                    const bool delayed = CombatNow()-releasedAt >= 1000;
                    if (current > 0.f && full > 0.f && full < 1.e12f && visible && maximum &&
                        !Dying(ctl) && (!delayed || current > full)) {
                        // Allow different scales for displayed HP and the health record.
                        const double gain = final ? 0.0 : (releasedAt-parkedAt) * (double)g_scoutRegenPercent / 100000.0;
                        const double target = health + full * gain;
                        const double shown = hp + maximum * gain;
                        current = target < full ? (float)target : full;
                        visible = shown < maximum ? (uint32_t)shown : maximum;
                        CombatLog("recovery: Scout %u -> %u/%u HP, parked %lu ms",
                            hp,visible,maximum,releasedAt-parkedAt);
                    }
                }
            }
        } __except (EXCEPTION_EXECUTE_HANDLER) {}
        *this = {};
    }

    void tick(uint8_t* ch) {
        if (!g_drive || !g_protect || !g_ownedScout.same(Identity(ch))) {
            if (who.ch == ch || who.world != WorldId()) restore(false);
            return;
        }
        __try {
            uint8_t* ctl = *(uint8_t**)(ch+0xb00);
            if (!ctl || *(uintptr_t*)ctl != g_base+kRvaControllerVt) return;
            uint8_t* rec = *(uint8_t**)(ctl+0x2f0);
            if (!rec) return;
            float* current = (float*)(rec+0x3c);
            const float full = *(float*)(rec+0x38);
            uint32_t* visible = (uint32_t*)(ch+0xc8);
            const uint32_t maximum = *(uint32_t*)(ch+0xd0);
            if (!*visible || !maximum || !(*current > 0.f && full > 0.f && full < 1.e12f) || Dying(ctl)) return;
            if (!who.same(g_ownedScout) || record != rec) {
                who = g_ownedScout;
                record = rec;
                parkedAt = CombatNow();
                returning = false;
                hp = *visible < maximum ? *visible : maximum;
                health = *current < full ? *current : full;
            }
            if (*visible < maximum) { *visible = maximum; InterlockedIncrement(&g_refills); }
            *current = full * 5000.f;
        } __except (EXCEPTION_EXECUTE_HANDLER) {}
    }
};
static ParkedHealth g_parkedHealth;
