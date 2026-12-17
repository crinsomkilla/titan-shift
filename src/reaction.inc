// Ordinary enemies only. Let their own AI handle pursuit and attacks. Offer the
// player as a target to idle Titans, leaving any existing targets alone.
// A leg break or stagger slows just this character's simulation for a short time.
// Never move a character directly or leave a changed clip speed in the game.
struct EnemyReaction {
    uint8_t *ch, *ctl, *form;
    LONG mission;
    DWORD seen, hit, exposure, asked;
    int legs;
    bool assigned, tried;
};

// Character updates may run in parallel. Skip a busy bucket instead of waiting
// for another job, and never evict a live entry to make room for a new one.
struct ReactionBucket { volatile LONG busy; EnemyReaction entries[4]; };
static ReactionBucket g_reactions[64] = {};
static volatile LONG g_reactionFault = 0;

static ReactionBucket& ReactionBucketOf(uint8_t* ch) {
    const uintptr_t p = (uintptr_t)ch;
    return g_reactions[((p >> 4) ^ (p >> 10) ^ (p >> 16)) & 63];
}
static EnemyReaction* ReactionFind(ReactionBucket& bucket, uint8_t* ch, uint8_t* ctl,
                                    uint8_t* form, DWORD now, bool create) {
    const LONG mission = CombatMission();
    EnemyReaction* vacant = nullptr;
    for (EnemyReaction& r : bucket.entries) {
        if (!r.ch || r.mission != mission || r.form != form || now - r.seen > 2000 || (r.ch == ch && r.ctl != ctl)) {
            vacant = &r;
        } else if (r.ch == ch) {
            r.seen = now;
            return &r;
        }
    }
    if (!create || !vacant) return nullptr;
    *vacant = {};
    vacant->ch = ch; vacant->ctl = ctl; vacant->form = form;
    vacant->mission = mission; vacant->seen = now;
    return vacant;
}

// Called on a confirmed impact. The update for the enemy itself applies it.
static void ReactionMark(uint8_t* ch, int legs, DWORD exposedMs) {
    if (!ch || !g_driveChar) return;
    uint8_t* ctl = nullptr;
    __try { ctl = *(uint8_t**)(ch + 0xb00); }
    __except (EXCEPTION_EXECUTE_HANDLER) { return; }
    ReactionBucket& bucket = ReactionBucketOf(ch);
    if (InterlockedCompareExchange(&bucket.busy, 1, 0)) return;
    const DWORD now = CombatNow();
    if (EnemyReaction* r = ReactionFind(bucket, ch, ctl, g_driveChar, now, true)) {
        r->hit = now; r->legs = legs; r->exposure = (std::min)(exposedMs, (DWORD)10000);
    }
    InterlockedExchange(&bucket.busy, 0);
}

static float ReactionApply(ReactionBucket& bucket, uint8_t* ch, uint8_t* form, float dt) {
    __try {
        Char enemy = {};
        if (!ReadChar(ch, &enemy) || !Movable(enemy) || (enemy.flags & 2)) return dt;
        const uint16_t type = CharType(ch);
        if (type < 400 || type >= 700 || TypeGroup(type) != 101) return dt;
        uint8_t* ctl = *(uint8_t**)(ch + 0xb00);
        if (!ctl || Dying(ctl)) return dt;
        uint8_t* rec = *(uint8_t**)(ctl + 0x2f0);
        if (!rec || (*(uint32_t*)(rec + 0xb8) & 0x100)) return dt; // protected objective
        const bool active = CombatReactionsEnabled() && form == g_driveChar;
        const DWORD now = CombatNow();
        EnemyReaction* r = ReactionFind(bucket, ch, ctl, form, now, false);
        const bool slowed = active && r && now - r->hit < r->exposure;
        const int legs = active && r && now - r->hit < 6000 ? r->legs : 0;
        const float step = dt * (slowed ? 0.3f : legs >= 2 ? 0.5f : legs == 1 ? 0.75f : 1.f);

        uint8_t* target = *(uint8_t**)(ch + 0xb10);
        if (r && target != form) r->assigned = false;
        const bool owned = r && r->assigned;
        if (*(uint8_t**)(ch + 0xb18) || (target && !owned)) return step;
        if (!owned && (!active || !g_aggroMeters || slowed || g_reactionFault || !g_aimHooked)) return step;
        Char player = {};
        if (!ReadChar(form, &player) || player.ctlVt != kRvaControllerVt || !player.hp) return step;
        const float distance = Flat(enemy.pos, player.pos), radius = g_aggroMeters * 100.f;
        if (owned) {
            // Release only a target this helper acquired, with some distance
            // hysteresis to avoid thrashing along the edge of the radius.
            if (!active || !radius || slowed || distance > radius * 1.5f) {
                ClearTarget(ch);
                r->assigned = false;
            }
            return step;
        }
        if (player.team != 0 || !(distance <= radius) || !(fabsf(enemy.pos[1] - player.pos[1]) < 2500.f)) return step;
        if (!r) r = ReactionFind(bucket, ch, ctl, form, now, true);
        if (!r || (r->tried && now - r->asked < 1500)) return step;
        r->asked = now; r->tried = true;
        // Use the existing version-checked target gate. The game manages its
        // own attacker list and may immediately choose a different target.
        typedef void (*SetTargetFn)(uint8_t*, uint8_t*);
        ((SetTargetFn)(g_base + kRvaSetTarget))(ch, form);
        r->assigned = *(uint8_t**)(ch + 0xb10) == form;
        static volatile LONG reports = 0;
        if (InterlockedIncrement(&reports) <= 12)
            CombatLog("combat: idle Titan type %u at %.1f m, shifter target %s", (unsigned)type, distance / 100.f, r->assigned ? "accepted" : "declined");
        return step;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        if (!InterlockedExchange(&g_reactionFault, 1)) CombatLog("combat: enemy reaction fault, new target requests disabled");
        return dt;
    }
}

static float EnemyReactionTick(uint8_t* ch, float dt) {
    uint8_t* form = g_tfEren;
    if (!g_transformed || !form || !ch || ch == form || ch == g_playerChar || !(dt > 0.f)) return dt;
    ReactionBucket& bucket = ReactionBucketOf(ch);
    if (InterlockedCompareExchange(&bucket.busy, 1, 0)) return dt;
    const float step = ReactionApply(bucket, ch, form, dt);
    InterlockedExchange(&bucket.busy, 0);
    return step;
}
