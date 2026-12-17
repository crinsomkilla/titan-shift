// Game-thread bridge for combat.h. All game object reads and writes are inside
// the caller's fault guard. No new engine addresses or persistent game data.
static Combat::Rules g_combat;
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
    "Nape open - get behind", "Defense broken", "Nape finish", "Guarded - stagger first",
    "L arm weak / Nape open", "R arm weak / Nape open", "L leg hit / Nape open",
    "R leg hit / Nape open", "Dazed / Nape open"
};
static volatile LONG g_combatNotice = 0;
static volatile DWORD g_noticeUntil = 0;
static void CombatNotice(const Combat::Result& result, DWORD now, unsigned left, bool guarded) {
    LONG id = 1 + (int)result.zone;
    if (result.finish) id = 15;
    else if (result.phase) id = 14;
    else if (left) id = result.broken ? 17 + (int)result.zone : 13;
    else if (result.broken) id = 8 + (int)result.zone;
    else if (guarded) id = 16;
    // A crowd around the player should not drown out a finish opportunity.
    if (!left && !result.finish && !result.phase && (g_combatNotice == 13 || g_combatNotice >= 17)
        && (LONG)(g_noticeUntil - now) > 0) return;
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
    t = {ch, ctl, rec, type, *(uint16_t*)(ch+0xb48), CombatMission()};
    return true;
}

struct CombatEnemy {
    CombatTarget identity;
    Combat::State state;
    float height;
    bool boss, ordinary, special;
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
        if (e.identity.ctl == attackerCtl && e.identity.mission == CombatMission() &&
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
static Combat::Sweep SwingPath(uint8_t* me, uint32_t move) {
    static Combat::Sweep last = {};
    static LONG id = 0;
    Combat::Sweep path = {};
    const int slot = Combat::FootMove(move) ? 16 : 26;
    for (int i=0; i<2; ++i) {
        path.valid[i] = CombatBone(*(uint8_t**)(me+0xb00), slot+i, CombatPosition(me), path.to[i]);
        path.from[i] = id == g_blowId && last.valid[i] ? last.to[i] : path.to[i];
    }
    id = g_blowId;
    last = path;
    return path;
}
static bool Facing(uint8_t* me, float* f);
static Combat::BodyPoints EnemyBody(CombatEnemy& enemy) {
    using namespace Combat;
    const CombatTarget& t = enemy.identity;
    BodyPoints b = {};
    b.root = CombatPosition(t.ch);
    float f[2] = {};
    if (!Facing(t.ch, f)) { f[0] = *(float*)(t.ch+0x70); f[1] = *(float*)(t.ch+0x78); }
    b.forward = {f[0],0.f,f[1]};
    const float reported = *(float*)(t.ch+0x30);
    const bool head = CombatBone(t.ctl, 8, b.root, b.crown) && b.crown.y > b.root.y + 150.f;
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
    bool colossal;
    Combat::Point origin, heading;
    float reach;
    Combat::Sweep path;
};
static bool CombatHit(const CombatTarget& t, const CombatBlow& attack, bool land = true) {
    using namespace Combat;
    const DWORD now = CombatNow();
    CombatEnemy* e = EnemyState(t, now);
    if (!e || e->state.seen(attack.source, attack.id)) return false;
    const BodyPoints body = EnemyBody(*e);
    const Contact hit = Locate(body, attack.path, attack.origin, attack.heading,
                               attack.reach, attack.source, attack.move, attack.kind, attack.colossal);
    // Reserve range-only assistance for the actual impact frame. Otherwise
    // the first frame of the windup consumes a hit before the hand arrives.
    if (!land && !hit.measured) return false;
    const Point dir = body.root-attack.origin;
    const float rear = Rear(body.forward.x, body.forward.z, dir.x, dir.z);
    const bool tough = NeedsOpening(body.height, e->boss, e->special, g_combat);
    const Impact input = {attack.id, now, attack.source, attack.move, hit.zone, attack.kind,
                          tough, e->boss, attack.colossal, rear, hit.aimed};
    const Result result = Resolve(e->state, input, g_combat);
    if (!result.accepted || (result.finish && !SlayByForm(t.ch))) return false;
    const unsigned left = e->state.remaining(now, g_combat);
    const float loss = result.finish ? 0.f : BodyDamage(*e, result.points);
    if (!result.finish && e->ordinary) ReactionMark(t.ch, e->state.legs(g_combat), left);
    const bool guarded = tough && rear >= g_combat.rearCos && (hit.aimed || hit.zone == Nape);
    CombatNotice(result, now, left, guarded);
    const float p[] = {hit.at.x,hit.at.y,hit.at.z};
    // Normal numbers show combat points. Only a confirmed nape finish gets a burst.
    DmgShow(p, result.finish ? *(uint32_t*)(t.ch+0xc8) : (uint32_t)result.points, result.finish);
    if (result.broken || result.phase)
        EffAsk(1031,p[0],p[1],p[2],0.f,(std::min)(0.85f,body.height/3000.f),0,1400);
    if (g_traceCombat)
        CombatLog("combat: type=%u cm=%.0f tough=%d boss=%d blow=%u mode=%d part=%s rear=%.2f power=%d lostHP=%.1f break=%d open=%u phase=%d finish=%d",
            (unsigned)t.type, body.height, (int)tough, (int)e->boss, attack.id, (int)attack.source,
            kCombatText[1+result.zone], rear, result.points, loss, (int)result.broken, left, e->state.phases, (int)result.finish);
    return true;
}
