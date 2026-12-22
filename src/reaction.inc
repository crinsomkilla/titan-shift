// Offer the shifter to nearby idle ordinary Titans. The game still owns their
// movement, attacks and any targets it picks. Limb injuries scale only the
// affected character's update step while the player drives the same form.
struct EnemyReaction {
    CombatTarget identity;
    uint8_t* form;
    DWORD seen, hit, exposure;
    int legs;
    Resilience::Pursuit pursuit;
};

// Character updates may run in parallel. Skip a busy bucket instead of waiting
// for another job, and never evict a live entry to make room for a new one.
struct ReactionBucket { volatile LONG busy, used; EnemyReaction entries[4]; };
static ReactionBucket g_reactions[64] = {};
static volatile LONG g_reactionFault = 0;

static ReactionBucket& ReactionBucketOf(uint8_t* ch) {
    const uintptr_t p = (uintptr_t)ch;
    return g_reactions[((p >> 4) ^ (p >> 10) ^ (p >> 16)) & 63];
}
static EnemyReaction* ReactionFind(ReactionBucket& bucket, uint8_t* ch, DWORD now,
                                    EnemyReaction*& vacant) {
    const LONG mission = (LONG)WorldId();
    for (EnemyReaction& r : bucket.entries) {
        if (r.identity.ch && (r.identity.mission != mission || now - r.seen > 2000)) r = {};
        if (!r.identity.ch) vacant = &r;
        else if (r.identity.ch == ch) return &r;
    }
    return nullptr;
}
static bool ReactionEligible(uint8_t* ch, CombatTarget& t) {
    if (!EnemyTarget(ch, t)) return false; // excludes the Scout, objectives and dying enemies
    const bool listed = CombatListed(t.type, g_bossTypes) || CombatListed(t.type, g_specialTypes);
    const bool gauge = (*(uint32_t*)(t.ctl + 0x1f4) & 0x800) != 0;
    return Resilience::OrdinaryTitan(t.type, TypeGroup(t.type), gauge, listed);
}

// Called on a confirmed impact. The update for the enemy itself applies it.
static void ReactionMark(uint8_t* ch, int legs, DWORD exposedMs) {
    uint8_t* form = g_driveChar;
    if (!ch || !form || !CombatReactionsEnabled()) return;
    CombatTarget target = {};
    __try { if (!ReactionEligible(ch, target)) return; }
    __except (EXCEPTION_EXECUTE_HANDLER) { return; }
    ReactionBucket& bucket = ReactionBucketOf(ch);
    if (InterlockedCompareExchange(&bucket.busy, 1, 0)) return;
    const DWORD now = CombatNow();
    EnemyReaction* vacant = nullptr;
    EnemyReaction* r = ReactionFind(bucket, ch, now, vacant);
    if (!r) r = vacant;
    if (r) {
        if (!SameTarget(r->identity, target) || r->form != form) *r = {};
        r->identity = target; r->form = form; r->seen = now;
        r->hit = now; r->legs = legs; r->exposure = (std::min)(exposedMs, (DWORD)10000);
        InterlockedExchange(&bucket.used, 1);
    }
    InterlockedExchange(&bucket.busy, 0);
}

static Resilience::Pursuit::Focus ReactionFocus(uint8_t* ch, uint8_t* form) {
    using Focus = Resilience::Pursuit::Focus;
    // ClearTarget affects both slots. If the game uses the other one, leave
    // both alone even if the first still points to the form we requested.
    if (*(uint8_t**)(ch + 0xb18)) return Focus::Other;
    uint8_t* target = *(uint8_t**)(ch + 0xb10);
    if (!target) return Focus::Idle;
    return target == form ? Focus::Form : Focus::Other;
}

static float ReactionApply(ReactionBucket& bucket, uint8_t* ch, uint8_t* form, float dt) {
    using Pursuit = Resilience::Pursuit;
    __try {
        const DWORD now = CombatNow();
        EnemyReaction* vacant = nullptr;
        EnemyReaction* r = ReactionFind(bucket, ch, now, vacant);
        if (!r && (!form || !vacant || !g_aggroMeters || g_reactionFault || !g_aimHooked)) return dt;
        CombatTarget target = {};
        Char enemy = {};
        if (!ReadChar(ch, &enemy) || !Movable(enemy) || !ReactionEligible(ch, target) ||
            (r && !SameTarget(r->identity, target))) {
            if (r) *r = {};
            return dt;
        }

        const bool active = form && (!r || r->form == form);
        if (r) r->seen = now;
        const bool slowed = active && r && now - r->hit < r->exposure;
        const int legs = active && r && now - r->hit < 6000 ? r->legs : 0;
        const float step = dt * (slowed ? 0.3f : legs >= 2 ? 0.5f : legs == 1 ? 0.75f : 1.f);

        Pursuit fresh = {};
        Pursuit& pursuit = r ? r->pursuit : fresh;
        const auto focus = ReactionFocus(ch, r ? r->form : form);
        if (active && !pursuit.assigned && focus != Pursuit::Focus::Idle) return step;
        Char player = {};
        const bool chase = active && !slowed && g_aggroMeters && !g_reactionFault && g_aimHooked &&
            ReadChar(form, &player) && player.ctlVt == kRvaControllerVt && player.hp && player.team == 0;
        const auto action = pursuit.update(now, focus, g_aggroMeters * 100.f, enemy.pos,
                                           chase ? player.pos : nullptr);
        // Another game job can change its mind while we read the form.
        // Recheck both target slots immediately before either operation.
        if (action == Pursuit::Action::Release && r && ReactionFocus(ch, r->form) == Pursuit::Focus::Form)
            ClearTarget(ch);
        if (!active) {
            if (r) *r = {};
            return dt;
        }
        if (action != Pursuit::Action::Request || !CombatReactionsEnabled() ||
            form != g_tfEren || form != g_driveChar || ReactionFocus(ch, form) != Pursuit::Focus::Idle)
            return step;
        if (!r) {
            r = vacant;
            r->identity = target; r->form = form; r->seen = now; r->pursuit = fresh;
            InterlockedExchange(&bucket.used, 1);
        }
        // Use the existing version-checked target gate. The game manages its
        // own attacker list and may immediately choose a different target.
        typedef void (*SetTargetFn)(uint8_t*, uint8_t*);
        ((SetTargetFn)(g_base + kRvaSetTarget))(ch, form);
        r->pursuit.confirm(ReactionFocus(ch, form) == Pursuit::Focus::Form, enemy.pos);
        static volatile LONG reports = 0;
        if (InterlockedIncrement(&reports) <= 12)
            CombatLog("combat: idle Titan type %u at %.1f m, shifter target %s", (unsigned)target.type,
                      Flat(enemy.pos, player.pos) / 100.f, r->pursuit.assigned ? "accepted" : "declined");
        return step;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        if (!InterlockedExchange(&g_reactionFault, 1)) CombatLog("combat: enemy reaction fault, new target requests disabled");
        return dt;
    }
}

static float EnemyReactionTick(uint8_t* ch, float dt) {
    uint8_t* form = g_tfEren;
    if (!ch || ch == form || ch == g_playerChar || !(dt > 0.f)) return dt;
    if (!CombatReactionsEnabled() || form != g_driveChar) form = nullptr;
    // A switch, failed shift or scene can remove the form between two enemy
    // updates. Finish cleanup on the enemy's own thread without reading the old form.
    ReactionBucket& bucket = ReactionBucketOf(ch);
    if (!form && !bucket.used) return dt;
    if (InterlockedCompareExchange(&bucket.busy, 1, 0)) return dt;
    const float step = ReactionApply(bucket, ch, form, dt);
    if (!form) {
        bool used = false;
        for (const EnemyReaction& r : bucket.entries) used |= r.identity.ch != nullptr;
        if (!used) InterlockedExchange(&bucket.used, 0);
    }
    InterlockedExchange(&bucket.busy, 0);
    return step;
}
