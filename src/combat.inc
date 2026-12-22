// Game-thread bridge for combat.h. All game object reads and writes are inside
// the caller's fault guard. No new engine addresses or persistent game data.
static Combat::Rules g_combat;
static Combat::Windows g_realWindows;
static Combat::MissTrace g_miss;
static int g_bodyPercent = 12, g_traceCombat = 0;
static uint16_t g_specialTypes[64] = {}, g_bossTypes[64] = {};

static void CombatTypes(const char* ini, const char* key, uint16_t (&types)[64]) {
    char buf[512];
    GetPrivateProfileStringA("Combat", key, "", buf, sizeof(buf), ini);
    int count = 0;
    for (const char* p = buf; *p && count < 64; ) {
        while (*p == ' ' || *p == ',') ++p;
        char* end = nullptr;
        const long id = strtol(p, &end, 10);
        if (end == p) break;
        if (id > 0 && id < 65535) types[count++] = (uint16_t)id;
        p = end;
    }
}
static void CombatLoad(const char* ini) {
    g_combat.durability = ModSetting("Combat", "LimbDurability", 100, 20, 1000, ini);
    g_combat.stagger = ModSetting("Combat", "StaggerThreshold", 100, 20, 1000, ini);
    g_combat.openingMs = ModSetting("Combat", "NapeSeconds", 4, 1, 10, ini) * 1000u;
    g_combat.bossOpenings = ModSetting("Combat", "BossNapeHits", 2, 2, 10, ini);
    g_combat.tallCm = ModSetting("Combat", "StunHeightCm", 1500, 100, 10000, ini);
    g_combat.rearCos = cosf(ModSetting("Combat", "RearArcDegrees", 120, 20, 180, ini) * 0.00872664626f);
    g_aggroMeters = ModSetting("Combat", "AggroMeters", 65, 0, 200, ini);
    g_bodyPercent = ModSetting("Combat", "BodyDamagePercent", 12, 0, 25, ini);
    g_traceCombat = ModSetting("Combat", "TraceHits", 0, 0, 1, ini);
    CombatTypes(ini, "StunTypes", g_specialTypes);
    CombatTypes(ini, "BossTypes", g_bossTypes);
    Log("combat: limb %d, stagger %d, nape %u ms, tall %d cm, idle targeting %d m",
        g_combat.durability, g_combat.stagger, g_combat.openingMs, g_combat.tallCm, g_aggroMeters);
}
static bool CombatListed(uint16_t type, const uint16_t (&types)[64]) {
    for (uint16_t t : types) { if (!t) break; if (type == t) return true; }
    return false;
}

static const char* const kCombatText[] = {
    "", "Left arm", "Right arm", "Left leg", "Right leg", "Head", "Body", "Nape",
    "Left arm weakened", "Right arm weakened", "Left leg slowed", "Right leg slowed", "Dazed",
    "Nape open", "Defense broken", "Nape finish", "Guarded - stagger first",
    "L arm weak / Nape open", "R arm weak / Nape open", "L leg hit / Nape open",
    "R leg hit / Nape open", "Dazed / Nape open",
    "L arm / Nape open", "R arm / Nape open", "L leg / Nape open",
    "R leg / Nape open", "Head / Nape open", "Body / Nape open"
};
static volatile LONG g_combatNotice = 0, g_staggerPercent = -1;
static volatile DWORD g_noticeUntil = 0;
static void CombatNotice(const Combat::Result& result, DWORD now, unsigned left, bool guarded, int pressure) {
    LONG id = 1 + (int)result.zone;
    if (result.finish) id = 15;
    else if (result.phase) id = 14;
    else if (left) {
        if (result.broken) id = 17 + (int)result.zone;
        else if (result.opened) id = 13;
        else id = 22 + (int)result.zone;
    }
    else if (result.broken) id = 8 + (int)result.zone;
    else if (guarded) id = 16;
    // A crowd around the player should not drown out a finish opportunity.
    if (!left && !result.finish && !result.phase && (g_combatNotice == 13 || g_combatNotice >= 17)
        && (LONG)(g_noticeUntil - now) > 0) return;
    if (g_combatNotice == 15 && !result.finish && (LONG)(g_noticeUntil-now) > 800) return;
    g_staggerPercent = (left || result.phase || result.finish) ? -1 : 100*pressure/g_combat.stagger;
    g_noticeUntil = now + (left && !result.finish ? left : 1400u);
    InterlockedExchange(&g_combatNotice, id);
}

struct CombatTarget {
    uint8_t *ch, *ctl, *record;
    uint16_t type, index;
    LONG mission;
};
static bool SameTarget(const CombatTarget& a, const CombatTarget& b) {
    return a.ch == b.ch && a.ctl == b.ctl && a.record == b.record &&
        a.type == b.type && a.index == b.index && a.mission == b.mission;
}
static bool EnemyTarget(uint8_t* ch, CombatTarget& t) {
    if (!ch || ch == g_driveChar || ch == g_playerChar || ch[0x20b] != 1 ||
        (*(uint64_t*)(ch+0x90) & 2) || !*(uint32_t*)(ch+0xc8)) return false;
    const uint16_t type = *(uint16_t*)(ch+0x44);
    if (type < 400) return false;
    uint8_t* ctl = *(uint8_t**)(ch+0xb00);
    if (!ctl || *(uintptr_t*)ctl != g_base + kRvaControllerVt || Dying(ctl)) return false;
    uint8_t* rec = *(uint8_t**)(ctl+0x2f0);
    if (!rec || (*(uint32_t*)(rec+0xb8) & 0x100)) return false; // game-protected objective
    t = {ch, ctl, rec, type, *(uint16_t*)(ch+0xb48), (LONG)WorldId()};
    return true;
}

struct CombatEnemy {
    CombatTarget identity;
    Combat::State state;
    float height;
    bool boss, ordinary, special;
    Combat::BodyPoints pose;
    uint32_t poseBlow, poseSequence;
};
static CombatEnemy g_enemies[768] = {}; // two lists of at most 350
static unsigned EnemyIndex(uint8_t* ctl) {
    const uintptr_t v = (uintptr_t)ctl;
    return (unsigned)(((v >> 4) ^ (v >> 15)) % 768);
}
static CombatEnemy* EnemyState(const CombatTarget& target, DWORD now) {
    CombatEnemy* vacant = nullptr;
    for (unsigned i = EnemyIndex(target.ctl), n = 0; n < 768; ++n, i = (i+1)%768) {
        CombatEnemy& e = g_enemies[i];
        if (!e.identity.ctl) { if (!vacant) vacant = &e; break; }
        if (e.identity.ctl == target.ctl) {
            if (SameTarget(e.identity, target) && now-e.state.last <= 30000u) return &e;
            vacant = &e;
            break;
        }
        if (e.identity.mission != target.mission || now-e.state.last > 30000u) {
            if (!vacant) vacant = &e;
        }
    }
    if (!vacant) return nullptr;
    *vacant = {};
    vacant->identity = target;
    vacant->state.last = now;
    const int type = target.type;
    bool shifter = type == 740 || type == 696 || type == 892;
    for (const ShifterDef& d : kShifters) if (d.type == type) shifter = true;
    vacant->boss = shifter || CombatListed(target.type, g_bossTypes);
    vacant->ordinary = !vacant->boss && type < 700 && TypeGroup(target.type) == 101;
    vacant->special = CombatListed(target.type, g_specialTypes);
    return vacant;
}

// Called only while updating the driven form. Never dereference an attacker
// pointer left in the hit history after its original character has gone away.
static float EnemyPower(uint8_t* attackerCtl) {
    const DWORD now = CombatNow();
    for (unsigned i = EnemyIndex(attackerCtl), n = 0; n < 768; ++n, i = (i+1)%768) {
        const CombatEnemy& e = g_enemies[i];
        if (!e.identity.ctl) break;
        if (e.identity.ctl == attackerCtl && e.identity.mission == (LONG)WorldId() &&
            now-e.state.last < 30000u) return e.state.power(g_combat);
    }
    return 1.f;
}

static Combat::Point CombatPosition(uint8_t* ch) {
    const float* p = (const float*)(ch+0x60);
    return {p[0], p[1], p[2]};
}
static bool CombatBone(uint8_t* ctl, int slot, Combat::Point root, Combat::Point& out) {
    float p[3];
    if (!BoneAt(ctl, slot, p)) return false;
    const Combat::Point q = {p[0],p[1],p[2]};
    if (!(Combat::Length2(q-root) < 12000.f*12000.f) || !(Combat::Length2(q) > 0.f)) return false;
    out = q;
    return true;
}
static bool Facing(uint8_t* me, float* f);
static Combat::Sweep SwingPath(uint8_t* me, uint32_t move, float t) {
    static Combat::LimbFrame last = {};
    static LONG id = 0;
    static uint32_t state = 0;
    static uint32_t sequence = 0;
    static bool observed = false;
    Combat::LimbFrame frame = {};
    frame.root = CombatPosition(me);
    frame.time = t;
    const bool bite = Combat::BiteMove(move);
    const bool ram = Combat::RamMove(move);
    const int slot = bite ? 8 : Combat::FootMove(move) ? 16 : 26;
    uint8_t* ctl = *(uint8_t**)(me+0xb00);
    if (ram) {
        // A ram makes contact with the front of the body, even with
        // stationary hands. Follow the moving chest and lower body.
        float f[2];
        Combat::Point head;
        if (Facing(me,f) && CombatBone(ctl,8,frame.root,head)) {
            const Combat::Point axis = head-frame.root;
            const Combat::Point front = {f[0]*axis.y*0.14f,0.f,f[1]*axis.y*0.14f};
            frame.tip[0] = frame.root + axis*0.68f + front;
            frame.tip[1] = frame.root + axis*0.27f + front;
            frame.valid[0] = frame.valid[1] = axis.y > 100.f;
        }
    } else {
        for (int i=0; i<(bite ? 1 : 2); ++i)
            frame.valid[i] = CombatBone(ctl, slot+i, frame.root, frame.tip[i]);
    }
    const bool same = id == g_blowId && state == g_run.seen;
    const bool carried = ram || bite || Combat::MoveFor(move) == Combat::Grapple;
    const float end = carried && g_run.open && t > g_run.w1 ? t : g_run.w1;
    Combat::Sweep path = Combat::ClipSwing(same ? last : frame,frame,g_run.w0,end,carried,&g_realWindows);
    if (!same) observed = false;
    observed |= path.observed;
    path.observed = observed;
    if (!++sequence) ++sequence;
    path.sequence = sequence;
    id = g_blowId;
    state = g_run.seen;
    last = frame;
    return path;
}
// The controls panel reads a short text cue, never a character pointer.
// Refresh the angle on the chosen enemy's own update. No aim or AI changes.
static SRWLOCK g_guideLock = SRWLOCK_INIT;
static CombatTarget g_guideTarget = {};
static DWORD g_guideEnd = 0;
static volatile DWORD g_guideAt = 0;
static volatile LONG g_guideHint = 0;
static uint8_t* volatile g_guideActor = nullptr;
static void GuideStart(const CombatTarget& t, DWORD end) {
    if (!TryAcquireSRWLockExclusive(&g_guideLock)) return;
    g_guideTarget = t;
    g_guideEnd = end;
    g_guideActor = t.ch;
    InterlockedExchange(&g_guideHint,0);
    ReleaseSRWLockExclusive(&g_guideLock);
}
static int GuideAngle(uint8_t* ch, uint8_t* me) {
    CombatTarget t;
    if (!EnemyTarget(ch,t) || !SameTarget(t,g_guideTarget)) return 0;
    float target[2], player[2];
    if (!Facing(ch,target) || !Facing(me,player)) return 0;
    const auto d = CombatPosition(ch)-CombatPosition(me);
    if (Combat::Rear(target[0],target[1],d.x,d.z) < g_combat.rearCos) return 1;
    if (Combat::Rear(player[0],player[1],d.x,d.z) < 0.85f) return 2;
    return 3;
}
static void GuideTick(uint8_t* ch, uint8_t* me) {
    if (ch != g_guideActor || !TryAcquireSRWLockExclusive(&g_guideLock)) return;
    const DWORD now = CombatNow();
    int hint = 0;
    if (ch == g_guideActor && me && (LONG)(g_guideEnd-now) > 0) {
        __try { hint = GuideAngle(ch,me); }
        __except (EXCEPTION_EXECUTE_HANDLER) {}
    } else if (ch == g_guideActor) g_guideActor = nullptr;
    if (ch == g_guideActor || !g_guideActor) {
        g_guideAt = now;
        InterlockedExchange(&g_guideHint,hint);
    }
    ReleaseSRWLockExclusive(&g_guideLock);
}
static const char* GuideText() {
    static const char* const hints[] = {nullptr,"Circle behind","Face its back","Rear lined up"};
    const LONG hint = g_guideHint;
    return hint > 0 && hint <= 3 && CombatNow()-g_guideAt < 300u ? hints[hint] : nullptr;
}
static Combat::BodyPoints EnemyBody(CombatEnemy& enemy) {
    using namespace Combat;
    const CombatTarget& t = enemy.identity;
    BodyPoints b = {};
    b.root = CombatPosition(t.ch);
    float f[2] = {};
    if (!Facing(t.ch, f)) { f[0] = *(float*)(t.ch+0x70); f[1] = *(float*)(t.ch+0x78); }
    const float len = sqrtf(f[0]*f[0] + f[1]*f[1]);
    if (len > 0.3f && len < 2.f) b.forward = {f[0]/len,0.f,f[1]/len};
    const float reported = *(float*)(t.ch+0x30);
    const bool head = CombatBone(t.ctl, 8, b.root, b.crown) && b.crown.y > b.root.y + 150.f;
    b.headValid = head;
    const float above = head ? b.crown.y-b.root.y : 0.f;
    const float estimate = Height(reported, above);
    if (head || (reported >= 200.f && reported != 2200.f))
        enemy.height = (std::max)(enemy.height, estimate);
    b.height = enemy.height > 0.f ? enemy.height : estimate;
    if (!head) b.crown = b.root + Point{0.f,0.92f*b.height,0.f};
    const Point right = {b.forward.z,0.f,-b.forward.x};
    const int slots[] = {26,27,16,17};
    for (int i=0; i<4; ++i) {
        if (!CombatBone(t.ctl, slots[i], b.root, b.tips[i])) {
            b.tips[i] = b.root + right*((i%2 ? 1.f : -1.f)*b.height*(i < 2 ? 0.22f : 0.08f));
            b.tips[i].y += (i < 2 ? 0.48f : 0.06f)*b.height;
        }
    }
    return b;
}

// Only the ordinary health record already used by KillChar. Leave scripted
// gauges alone. Never zero HP here or revive a target that allies just hit.
static float BodyDamage(const CombatEnemy& e, int power) {
    const CombatTarget& t = e.identity;
    if (!g_bodyPercent || !e.ordinary || (*(uint32_t*)(t.ctl+0x1f4) & 0x800)) return 0.f;
    const float full = *(float*)(t.record+0x38);
    float* hp = (float*)(t.record+0x3c);
    const float before = *hp;
    if (!(full > 1.f && full < 1e8f && before > 0.f && before <= full &&
          fabsf(before - (float)*(uint32_t*)(t.ch+0xc8)) <= 1.f &&
          fabsf(full - (float)*(uint32_t*)(t.ch+0xd0)) <= 1.f)) return 0.f;
    const float applied = (std::min)(before - (std::max)(1.f, full*0.25f),
                                      full * (float)(power*g_bodyPercent) / 5500.f);
    if (!(applied > 0.f)) return 0.f;
    *hp = before-applied;
    return applied;
}

struct CombatBlow {
    uint32_t id;
    Combat::Source source;
    Combat::Move move;
    int kind;
    int form;
    Combat::Point origin, heading;
    float reach;
    Combat::Sweep path;
    uint32_t action = 0, moveId = 0;
    bool berserk = false;
};
static bool CombatHit(const CombatTarget& t, const CombatBlow& attack, bool land = true) {
    using namespace Combat;
    const DWORD now = CombatNow();
    CombatEnemy* e = EnemyState(t, now);
    if (!e) return false;
    const bool repeat = e->state.seen(attack.source, attack.id);
    if (repeat && (attack.source != Melee || e->state.followThrough != attack.id)) return false;
    const BodyPoints body = EnemyBody(*e);
    BodyMotion motion = {};
    if (attack.source == Melee && attack.path.sequence) {
        if (e->poseBlow == attack.id && e->poseSequence+1 == attack.path.sequence)
            motion = Movement(e->pose,body);
        e->pose = body;
        e->poseBlow = attack.id;
        e->poseSequence = attack.path.sequence;
    }
    const Contact hit = Locate(body, attack.path, attack.origin, attack.heading,
                               attack.reach, attack.source, attack.move, attack.kind, attack.form == 700,motion,
                               g_traceCombat && attack.source == Melee ? &g_miss : nullptr);
    const Point dir = body.root-attack.origin;
    if (attack.source == Melee && !hit.measured && !hit.weapon &&
        AssistScore(attack.path,land,dir,attack.heading,attack.reach) < 0.f) return false;
    const bool neck = hit.nape && hit.measured && attack.path.inWindow;
    if (repeat && !neck) return false;
    const float rear = Rear(body.forward.x, body.forward.z, dir.x, dir.z);
    const bool tough = NeedsOpening(body.height, e->boss, e->special, g_combat);
    const Impact input = {attack.id, now, attack.source, attack.move, hit.zone, attack.kind,
                          tough, e->boss, rear, neck, attack.form, attack.action, attack.moveId, attack.berserk};
    const State before = e->state;
    const Result result = Resolve(e->state, input, g_combat);
    if (!result.accepted) return false;
    if (result.finish && !SlayByForm(t.ch)) {
        e->state = before; // a rejected request cannot spend the opening
        if (g_traceCombat) CombatLog("combat: no nape finish accepted for type %u",(unsigned)t.type);
        return false;
    }
    const unsigned left = e->state.remaining(now, g_combat);
    const float loss = result.finish ? 0.f : BodyDamage(*e, result.points);
    if (!result.finish && e->ordinary) ReactionMark(t.ch, e->state.legs(g_combat), left);
    const bool guarded = tough && rear >= g_combat.rearCos && neck;
    CombatNotice(result, now, left, guarded, e->state.pressure);
    if (left) GuideStart(t,now+left);
    const float p[] = {hit.at.x,hit.at.y,hit.at.z};
    // A burst denotes a neck finish. Never present the enemy's remaining
    // health as the strength of a blow.
    DmgShow(p, (uint32_t)result.points, result.finish);
    if (result.broken || result.phase)
        EffAsk(1031,p[0],p[1],p[2],0.f,(std::min)(0.85f,body.height/3000.f),0,1400);
    if (g_traceCombat)
        CombatLog("combat: type=%u cm=%.0f tough=%d boss=%d form=%d move=%u action=%u blow=%u mode=%d contact=%s measured=%d weapon=%d neckCm=%.0f rear=%.2f part=%s power=%d lostHP=%.1f break=%d open=%u phase=%d finish=%d",
            (unsigned)t.type, body.height, (int)tough, (int)e->boss, attack.form, attack.moveId,
            attack.action, attack.id, (int)attack.source, kCombatText[1+hit.zone],
            (int)hit.measured, (int)hit.weapon, hit.neckMiss, rear, kCombatText[1+result.zone], result.points,
            loss, (int)result.broken, left, e->state.phases, (int)result.finish);
    return true;
}
