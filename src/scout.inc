// Only protect the parked Scout. Human play belongs to the game's own
// health system. Restore the original values once, while still on the same
// actor and health record. Never revive a dead player or heal a replacement.
struct ParkedHealth {
    Transfer::Actor who = {};
    uint8_t* record = nullptr;
    uint32_t hp = 0;
    float health = 0.f;

    void restore() {
        if (!who.ch) return;
        __try {
            if (LiveScout(who)) {
                uint8_t* ctl = *(uint8_t**)(who.ch+0xb00);
                uint8_t* rec = ctl && *(uintptr_t*)ctl == g_base+kRvaControllerVt
                    ? *(uint8_t**)(ctl+0x2f0) : nullptr;
                if (rec && rec == record) {
                    float* current = (float*)(rec+0x3c);
                    const float full = *(float*)(rec+0x38);
                    if (*current > 0.f && full > 0.f) {
                        if (*current >= full) *current = health < full ? health : full;
                        uint32_t* visible = (uint32_t*)(who.ch+0xc8);
                        if (*visible > hp) *visible = hp;
                    }
                }
            }
        } __except (EXCEPTION_EXECUTE_HANDLER) {}
        *this = {};
    }

    void tick(uint8_t* ch) {
        if (!g_drive || !g_protect || !g_ownedScout.same(Identity(ch))) {
            if (who.ch == ch || who.world != WorldId()) restore();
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
            if (!*visible || !maximum || !(*current > 0.f && full > 0.f && full < 1.e12f)) return;
            if (!who.same(g_ownedScout) || record != rec) {
                who = g_ownedScout;
                record = rec;
                hp = *visible < maximum ? *visible : maximum;
                health = *current < full ? *current : full;
            }
            if (*visible < maximum) { *visible = maximum; InterlockedIncrement(&g_refills); }
            *current = full * 5000.f;
        } __except (EXCEPTION_EXECUTE_HANDLER) {}
    }
};
static ParkedHealth g_parkedHealth;
