// Run the real combat bridge against small synthetic actor buffers. This
// verifies which contacts reach the death request, not the game's animations.
#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include "../src/contact.h"

#include "mockwin.h"
static LONG g_blowId = 1;
static struct {
    unsigned seen; bool open; float w0, w1;
    uint32_t id = 1;
    int kind = 2;
    bool sampled = false, moved = false, assisted = false;
    float near_ = 0, side = 0;
} g_run = {1,false,0.4f,0.9f};
static int g_aggroMeters = 0;
static DWORD now = 32000, world = 1;
static DWORD CombatNow() { return now; }
static DWORD WorldId() { return world; }
static void Log(const char*,...) {}
static void CombatLog(const char*,...) {}
static int GetPrivateProfileStringA(const char*,const char*,const char*,char* b,int,const char*) {
    b[0] = 0; return 0;
}
static int ModSetting(const char*,const char*,int d,int,int,const char*) { return d; }


static uintptr_t g_base = 0, kRvaControllerVt = 0x80;
static uint8_t *g_driveChar, *g_playerChar;
static bool Dying(uint8_t*) { return false; }
static unsigned kills, points;
static bool accepted = true, head = true, burst;
static bool SlayByForm(uint8_t*) { if (accepted) ++kills; return accepted; }
static uint16_t TypeGroup(uint16_t type) { return type == 520 ? 101 : 21; }
struct ShifterDef { int type; };
static const ShifterDef kShifters[] = {{710}};
alignas(16) static uint8_t ch[3200], ctl[2048], rec[300], actor[3200], ourCtl[2048];
static float fistX;
static bool hand = true;
static bool BoneAt(uint8_t* c,int slot,float* v) {
    if (c == ctl && slot == 8 && head) {
        v[0] = v[2] = 0;
        v[1] = 1375;
        return true;
    }
    if (c == ourCtl && slot == 26 && hand) {
        v[0] = fistX;
        v[1] = 1240;
        v[2] = -105;
        return true;
    }
    return false;
}
static bool facingAway;
static bool Facing(uint8_t* who,float* f) { f[0] = 0; f[1] = who == actor && facingAway ? -1.f : 1.f; return true; }
static void ReactionMark(uint8_t*,int,DWORD);
static void DmgShow(const float*,uint32_t value,bool finish) { points = value; burst = finish; }
static void EffAsk(int,float,float,float,float,float,DWORD,DWORD) {}
#include "../src/combat.inc"
static uint32_t g_attackId = 4;
static int g_wpn = 0;
static bool Berserk() { return false; }
static int CharType(uint8_t*) { return 741; }
static int BaseOf(int type) { return type; }
static bool InFlightPath(const CombatBlow& attack, Combat::Point delta) {
    return Combat::FlightPath(attack.source,delta,attack.heading,attack.reach);
}
static bool FlyAdd(const CombatTarget&, const CombatBlow&, float) { return true; }
#include "../src/strikegroup.inc"
#include "../src/resilience.h"

static uint8_t* g_tfEren;
static bool g_aimHooked = true, steering = false;
static bool CombatReactionsEnabled() { return steering; }
struct Char { uint32_t hp; float pos[3]; uintptr_t ctlVt; int team; };
static bool ReadChar(uint8_t* who, Char* c) {
    c->hp = *(uint32_t*)(who+0xc8);
    c->team = who[0x20b];
    c->ctlVt = kRvaControllerVt;
    memcpy(c->pos,who+0x60,sizeof(c->pos));
    return true;
}
static bool Movable(const Char& c) { return c.team == 1 && c.hp; }
static float Flat(const float* a, const float* b) { return std::fabs(a[2]-b[2]); }
static unsigned requested, released;
static uint8_t*& primary = *(uint8_t**)(ch+0xb10);
static uint8_t*& secondary = *(uint8_t**)(ch+0xb18);
static void SetTarget(uint8_t* who,uint8_t* to) {
    assert(who == ch && to == actor && !primary && !secondary);
    primary = to;
    ++requested;
}
static void ClearTarget(uint8_t* who) {
    assert(who == ch && primary == actor && !secondary);
    primary = nullptr;
    ++released;
}
static uintptr_t kRvaSetTarget = (uintptr_t)SetTarget;
#include "../src/reaction.inc"

static void pursuit() {
    g_driveChar = g_tfEren = actor;
    *(uint32_t*)(actor+0xc8) = 1000;
    auto& distance = *(float*)(actor+0x68);
    distance = 5000.f;
    steering = true;
    auto tick = []() { now += 20; return EnemyReactionTick(ch,1.f); };
    // The game can use either target slot for its own script.
    primary = ctl;
    tick();
    primary = nullptr;
    secondary = ctl;
    tick();
    secondary = nullptr;
    *(uint32_t*)(rec+0xb8) = 0x100;
    tick();
    *(uint32_t*)(rec+0xb8) = 0;
    *(uint32_t*)(ctl+0x1f4) = 0x800;
    tick();
    *(uint32_t*)(ctl+0x1f4) = 0;
    g_specialTypes[0] = 520;
    tick();
    g_specialTypes[0] = 0;
    g_aggroMeters = 0;
    tick();
    g_aggroMeters = 65;
    assert(!requested);
    assert(tick() == 1 && requested == 1 && primary == actor);
    distance = 12000.f;
    assert(tick() == 1 && !primary && released == 1);
    distance = 5000.f;
    tick();
    assert(!primary);
    now += 1500;
    assert(tick() == 1 && primary == actor);
    ReactionMark(ch,1,250);
    assert(tick() == .3f && !primary && released == 2);
    now += 260;
    assert(tick() == .75f);
    now += 1300;
    tick();
    assert(primary == actor && requested == 3);
    steering = false;
    assert(tick() == 1 && !primary && released == 3);
    // Never clear a target the game selected without our request.
    steering = true;
    primary = actor;
    tick();
    steering = false;
    assert(tick() == 1 && primary == actor && released == 3);
}

static void crowd() {
    // Synthetic actors in two pool lists, shuffled by distance. No game files.
    alignas(16) static uint8_t other[4][3200], controllers[4][2048], records[4][304];
    alignas(16) static uint8_t pool[16], lists[2][2816];
    *(uint8_t**)(actor+0xae0) = pool;
    *(float*)(actor+0x60) = 0;
    *(float*)(actor+0x68) = -900;
    for (int i=0; i<2; ++i) {
        ((uint8_t**)pool)[i] = lists[i];
        *(uint64_t*)(lists[i]+0xaf0) = 2;
    }
    const float xs[] = {0,0,0,700};
    const float zs[] = {250,-1050,0,0};
    for (int i=0; i<4; ++i) {
        auto* c = other[i]; auto* ctl_ = controllers[i];
        ((uint8_t**)lists[i/2])[i%2] = c;
        *(uint8_t**)(c+0xb00) = ctl_;
        *(uintptr_t*)ctl_ = kRvaControllerVt;
        *(uint8_t**)(ctl_+0x2f0) = records[i];
        c[0x20b] = 1;
        *(uint16_t*)(c+0x44) = 520;
        *(float*)(c+0x30) = 1500;
        *(float*)(c+0x60) = xs[i];
        *(float*)(c+0x68) = zs[i];
        *(uint32_t*)(c+0xc8) = *(uint32_t*)(c+0xd0) = 1000;
        *(float*)(records[i]+0x38) = *(float*)(records[i]+0x3c) = 1000;
    }
    const float dir[] = {0.f,1.f};
    g_blowId = 50;
    hand = false;
    assert(!StrikeAround(actor,1600,0,dir,false,.45f));
    assert(StrikeAround(actor,1600,0,dir,true,.59f) == 1);
    for (int i=0; i<4; ++i)
        assert(*(float*)(records[i]+0x3c) == (i == 2 ? 880.f : 1000.f));
    assert(g_run.assisted && !g_run.moved);
    ++g_blowId;
    hand = true;
    fistX = -1200;
    assert(!StrikeAround(actor,1600,0,dir,false,.45f));
    fistX = -900;
    assert(!StrikeAround(actor,1600,0,dir,true,.59f)); // missed the entire group
    hand = false;
    assert(!StrikeAround(actor,1600,0,dir,true,.64f)); // missing after a known miss
    assert(g_run.moved && g_run.sampled);
    ++g_blowId;
    hand = true;
    fistX = -300;
    assert(!StrikeAround(actor,1600,0,dir,false,.44f));
    fistX = 300;
    assert(StrikeAround(actor,1600,0,dir,true,.56f) == 1);
    assert(!StrikeAround(actor,1600,0,dir,false,.59f));
    ++g_blowId;
    assert(StrikeAround(actor,1600,2,dir,false,.52f) == 4); // intentional radial move
    assert(!StrikeAround(actor,1600,2,dir,false,.55f));
}

int main() {
    CombatLoad("");
    *(uintptr_t*)ctl = kRvaControllerVt;
    *(uint8_t**)(ch+0xb00) = ctl;
    *(uint8_t**)(ctl+0x2f0) = rec;
    *(uint8_t**)(actor+0xb00) = ourCtl;
    ch[0x20b] = 1;
    *(uint16_t*)(ch+0x44) = 520;
    *(float*)(ch+0x30) = 1500;
    uint32_t& displayed = *(uint32_t*)(ch+0xc8);
    displayed = *(uint32_t*)(ch+0xd0) = 1000;
    float& hp = *(float*)(rec+0x3c);
    hp = *(float*)(rec+0x38) = 1000;
    CombatTarget t;
    assert(EnemyTarget(ch,t));
    CombatBlow h = {1,Combat::Melee,Combat::Upper,2,741,{0,0,-900},{0,0,1},1600,{}};
    assert(!CombatHit(t,h) && hp == 1000); // never assist outside the window
    h.path.inWindow = true;
    h.path.valid[0] = true;
    h.path.from[0] = {800,1200,-30};
    h.path.to[0] = {1100,1200,30};
    assert(!CombatHit(t,h) && hp == 1000 && !kills); // a sampled miss on the land frame
    h.path.valid[0] = false;
    h.path.observed = true;
    assert(!CombatHit(t,h) && hp == 1000); // late missing data cannot undo a miss
    h.path.observed = false;
    assert(!CombatHit(t,h,false) && hp == 1000);
    assert(CombatHit(t,h) && hp == 880 && !kills && points == 55 && g_staggerPercent == 55);
    assert(!CombatHit(t,h));
    displayed = (unsigned)hp;
    ++h.id;
    assert(CombatHit(t,h) && hp == 760 && !kills && g_combatNotice == 13 && g_staggerPercent == -1);
    *(float*)(actor+0x68) = 900;
    GuideTick(ch,actor);
    assert(!strcmp(GuideText(),"Circle behind"));
    *(float*)(actor+0x68) = -900;
    facingAway = true;
    GuideTick(ch,actor);
    assert(!strcmp(GuideText(),"Face its back"));
    facingAway = false;
    GuideTick(ch,actor);
    assert(!strcmp(GuideText(),"Rear lined up"));
    now += 300;
    assert(!GuideText());
    ++*(uint16_t*)(ch+0xb48);
    GuideTick(ch,actor);
    assert(!GuideText());
    --*(uint16_t*)(ch+0xb48);
    // An aimed, behind-the-target heavy attack without any sampled neck
    // contact used to kill here and print the remaining 760 HP.
    displayed = (unsigned)hp;
    ++h.id;
    assert(CombatHit(t,h) && !kills && !burst && points == 55 && g_combatNotice == 27);
    ++h.id;
    h.action = 9;
    ++g_blowId;
    fistX = -120;
    SwingPath(actor,1,0.45f);
    fistX = 120;
    h.path = SwingPath(actor,1,0.55f);
    assert(h.path.inWindow && h.path.valid[0]);
    head = false;
    assert(CombatHit(t,h) && !kills);
    head = true;
    h.origin.z = 900;
    h.heading.z = -1;
    ++h.id;
    assert(CombatHit(t,h) && !kills);
    h.origin.z = -900;
    h.heading.z = 1;
    ++h.id;
    accepted = false;
    assert(!CombatHit(t,h) && !kills && EnemyState(t,now)->state.remaining(now,g_combat));
    accepted = true;
    assert(CombatHit(t,h,false) && kills == 1 && g_combatNotice == 15 && burst && points == 55);
    assert(!CombatHit(t,h) && kills == 1);

    *(uint16_t*)(ch+0x44) = 710;
    assert(EnemyTarget(ch,t) && EnemyState(t,now)->boss);
    ++h.id;
    assert(CombatHit(t,h) && kills == 1);
    h.source = Combat::Blast; h.id = 1;
    assert(CombatHit(t,h) && !CombatHit(t,h) && kills == 1);

    ++world;
    *(uint16_t*)(ch+0x44) = 520;
    *(uint32_t*)(rec+0xb8) = 0x100;
    assert(!EnemyTarget(ch,t));
    *(uint32_t*)(rec+0xb8) = 0;
    assert(EnemyTarget(ch,t));
    CombatEnemy* e = EnemyState(t,now);
    assert(e && !e->boss && !e->state.pressure);
    for (int i=0; i<20; ++i) { displayed = (unsigned)hp; BodyDamage(*e,100); }
    assert(hp == 250.f);
    hp = 200; displayed = 200;
    assert(!BodyDamage(*e,100) && hp == 200.f);
    assert(EnemyPower(ctl) == 1.f);
    e->state.damage[0] = 100;
    assert(EnemyPower(ctl) == .7f);
    ++t.index;
    assert(EnemyState(t,now) && EnemyPower(ctl) == 1.f);
    pursuit();
    crowd();
    std::puts("PASS: nape contact, displayed power, protected HP, boss, slot reuse and mission-safe pursuit");
}
