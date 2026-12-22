// Exercise the worker's real handoff, cleanup and visibility paths using
// synthetic actors. Sleep advances mock game frames, with no Windows calls.
#include <cstdio>
#include <cstring>
#include <initializer_list>
#include "mockwin.h"
#include "../src/endurance.h"
#include "../src/padinput.h"

static DWORD now = 500, combatTime = 100;
static DWORD CombatNow() { return combatTime; }
static DWORD GetTickCount() { return now; }
static unsigned messages, cards, invalidated, moves;
static void CombatLog(const char*,...) { ++messages; }
static void Log(const char*,...) {}
static void Card(const char*,const char*,int,int,int) { ++cards; }
static void Sleep(DWORD);
static void InvalidateForm() { ++invalidated; }
static uintptr_t g_base, kRvaControllerVt = 1, kRvaComponentVt = 2, kRvaVisualVt = 3, kRvaModelVt = 4;
static LONG g_drive, g_tfBusy = 1, g_sceneCut, g_spawnState, g_transformed;
static bool VisualPointer(const void* p) { return p != nullptr; }
static float distance;
static float FloorBelow(const float*) { return distance; }
static bool motionReady = true;
static bool ApplyMove(uint8_t* ch,const float* target) {
    if (!motionReady) { motionReady = true; return false; }
    memcpy(ch+0x60,target,12);
    ++moves;
    return true;
}
static int NativeGroup(int) { return 24; }
static uint16_t TypeGroup(uint16_t type) { return type == 818 ? 31 : 24; }
static int BaseOf(int type) { return type == 770 || type == 775 ? 700 : type; }
static bool IsCorpse(const uint8_t*) { return false; }
#include "../src/actors.inc"
static LONG g_protect = 1, g_refills;
static bool Dying(uint8_t* ctl) { return (*(uint64_t*)(ctl+0xb8) & (1ull << 50)) != 0; }
#include "../src/scout.inc"
#include "../src/entry.inc"
#include "../src/visibility.inc"
#include "../src/world.inc"

struct ShifterDef { int type; float camH; };
static const ShifterDef form = {741,2200.f};
static bool g_poolHooked = true, g_inputHooked = true, g_shiftSpawn;
static int g_stage, g_trailN, g_trailHead, g_hpRevertReq, g_bUntil, g_driveFrames;
static int g_scoutTeamSaved, g_savedTeam, g_drivePin = 1, g_pinReady, g_inputFaults;
static DWORD g_drivenAt;
static LONG g_hideDepth, g_hideDefault;
static float g_parkOff[2], g_trailPrevY, g_camH;
static uint16_t g_spawnType, g_birthGroup;
static uint8_t *g_tfEren, *g_hpFor, *g_spawned;
static void* g_spawnPool;
static const char* g_spawnWhy = "";
static ShiftBudget g_shift;
static void DriveOn() {
    g_drive = 1;
    g_driveFrames = g_pinReady = 0;
    g_scoutTeamSaved = g_savedTeam = -1;
}
#include "../src/handoff.inc"
static bool busy, g_hitHooked = true, g_hpOn = true;
static int drained;
static bool FeelNothing(uint8_t*) { if (busy) return false; ++drained; return true; }
static int SetTeam(uint8_t* ch,int team) {
    const int old = ch[0x20b];
    ch[0x20b] = (uint8_t)team;
    return old;
}
static struct { uint8_t *form, *scout; LONG n, poise; } hits;
static auto* g_hit = &hits;
#include "../src/recovery.inc"

static uint8_t pool;
template<class T> static T& at(uint8_t* p,int off) { return *reinterpret_cast<T*>(p+off); }
struct Synthetic {
    alignas(16) uint8_t ch[0xc00] = {}, ctl[0x400] = {}, rec[0x100] = {};
    alignas(16) uint8_t vis[0x400] = {}, inst[0x200] = {}, display[0x40] = {};
    alignas(16) uint8_t ref[0x40] = {}, model[0x400] = {};
    Synthetic(uint16_t type,bool player) {
        at<uintptr_t>(ch,0x8d0) = kRvaComponentVt;
        at<uint16_t>(ch,0x44) = type;
        at<uint16_t>(ch,0xb48) = type;
        at<uint64_t>(ch,0x90) = player ? 2 : 0;
        at<uint32_t>(ch,0xc8) = 100;
        at<uint32_t>(ch,0xd0) = 100;
        at<float>(ch,0x78) = 1;
        ch[0x20b] = player ? 0 : 1;
        at<uint8_t*>(ch,0xae0) = &pool;
        at<uint8_t*>(ch,0xb00) = ctl;
        at<uintptr_t>(ctl,0) = kRvaControllerVt;
        at<uint16_t>(ctl,0x36) = type;
        at<uint8_t*>(ctl,0x2f0) = rec;
        at<uint8_t*>(ctl,0x308) = vis;
        at<uintptr_t>(vis,0) = kRvaVisualVt;
        at<uint8_t*>(vis,8) = ctl;
        at<uint8_t*>(vis,0x40) = inst;
        at<uint8_t*>(inst,0xe0) = ref;
        at<uint8_t*>(inst,0x190) = display;
        at<float>(display,0x28) = 0.8f;
        at<uint8_t*>(ref,0x28) = model;
        at<uintptr_t>(model,0) = kRvaModelVt;
        at<uint32_t>(model,0x380) = 42;
    }
};
static Synthetic scout(2,true), titan(741,false), other(818,false);
enum class Mode { Normal, NoControl, NoModel, NoFloor, Cancel, NoFrame, Waiting, Traveling, Stall };
static Mode mode;
static DWORD begin;
static void Sleep(DWORD ms) {
    now += ms;
    if (mode == Mode::Traveling) { ++g_worldId; g_playFrame = 0; return; }
    if (mode == Mode::NoFrame || (mode == Mode::Stall && now-begin < 650)) return;
    g_playFrame = now;
    distance = mode == Mode::NoFloor || now-begin < 120 ? -1.f : 1700.f;
    CaptureActor(scout.ch,true);
    if (g_spawnState == 1 && mode != Mode::Waiting) {
        g_spawnState = 3;
        if (mode == Mode::Cancel) return;
        g_ownedForm = Identity(titan.ch);
        g_stage = 5;
        g_spawned = titan.ch;
        g_spawnState = 2;
    }
    if (g_spawned && !g_drive) {
        at<uint8_t*>(titan.ref,0x28) = mode == Mode::NoModel ? nullptr : titan.model;
        TrackForm(titan.ch);
        CaptureActor(titan.ch,false);
    }
    if (g_drive) {
        ++g_driveFrames;
        g_savedTeam = 1;
        g_scoutTeamSaved = 0;
        if (mode != Mode::NoControl) g_pinReady = 1;
        g_drivenAt = now;
    }
}
static void setup(Mode next) {
    mode = next;
    g_drive = g_transformed = g_spawnState = 0;
    g_spawned = nullptr;
    g_shift.reset();
    g_ownedScout = Identity(scout.ch);
    g_playFrame = begin = now;
    g_stablePlay = 1;
    CaptureActor(scout.ch,true);
}
static void transfer() {
    PadInput pad;
    setup(Mode::Normal);
    pad.poll(now,PB_A,1,true,false);
    now += 16;
    pad.poll(now,PB_A | PadShiftMask(1),1,true,false);
    assert(pad.consume(now,true) && !pad.buttons(now));
    at<float>(scout.ch,0x60) = 1600;
    at<float>(scout.ch,0x64) = 1640;
    CaptureActor(scout.ch,true);
    Transfer::Sample sample;
    assert(CurrentScout(sample) && sample.moving);
    float ground = 0;
    assert(GroundForShift(sample,ground) && ground == 1700.f && cards == 1);
    g_enterLock = 1;
    g_enterAt = now;
    assert(Staging());
    // One slow game frame must not abandon an allocation.
    mode = Mode::Stall;
    begin = now;
    motionReady = false;
    assert(MakeBody(form) && moves == 1 && now-begin > 650);
    assert(g_spawnType == 741 && g_birthGroup == 24 && g_spawnPool == &pool);
    assert(at<float>(titan.ch,0x60) == 1600 && at<float>(titan.ch,0x64) == 300);
    assert(TakeControl(form) && g_transformed && !Staging());
    assert(g_shift.charges == 1 && g_shift.remaining == 90000);
    assert(g_driveFrames == 2);
    assert(g_tfEren == titan.ch && g_camH == form.camH && !g_trailN && !g_trailHead);
    assert(g_trailPrevY > 1e8f && !g_hpFor && !g_hpRevertReq && !g_bUntil);
    setup(Mode::NoControl);
    assert(MakeBody(form) && !TakeControl(form) && !g_transformed && g_shift.charges == 2);
    setup(Mode::NoModel);
    assert(!MakeBody(form) && invalidated && !g_transformed && g_shift.charges == 2);
    setup(Mode::NoFloor);
    assert(!GroundForShift(sample,ground) && now-begin >= 2200);
    setup(Mode::Waiting);
    assert(!MakeBody(form) && g_spawnState == 0);
    setup(Mode::Cancel);
    assert(!MakeBody(form) && g_spawnState == 4);
    setup(Mode::NoFrame);
    assert(!ReadFloor(sample,ground) && !CurrentScout(sample) && ShiftAreaLive());
    setup(Mode::Traveling);
    assert(!MakeBody(form) && !ShiftAreaLive() && !g_spawnState && !g_transformed);
    assert(g_shift.charges == 2);
}
static void lifetime() {
    setup(Mode::Normal);
    g_ownedForm = Identity(titan.ch);
    TrackForm(titan.ch);
    auto& flags = at<uint64_t>(titan.ch,0x90);
    RequestDespawn(g_ownedForm);
    at<uint8_t*>(titan.ctl,0x2f0) = other.rec;
    DespawnTick(titan.ch);
    assert(!flags); // recycled record in the same slot
    at<uint8_t*>(titan.ctl,0x2f0) = titan.rec;
    RequestDespawn(g_ownedForm);
    at<uint8_t*>(titan.ch,0xb00) = other.ctl;
    DespawnTick(titan.ch);
    assert(!flags); // rebuilt controller
    at<uint8_t*>(titan.ch,0xb00) = titan.ctl;
    RequestDespawn(g_ownedForm);
    combatTime += 2001;
    DespawnTick(titan.ch);
    assert(!flags); // expired in game time
    RequestDespawn(g_ownedForm);
    now += 24000;
    g_despawn.lock = 1;
    DespawnTick(titan.ch);
    assert(!flags && g_despawn.active);
    g_despawn.lock = 0;
    DespawnTick(titan.ch);
    assert(flags >> 63 && !g_despawn.active); // pause and lock contention
    flags = 2;
    RemoveHere(g_ownedForm);
    assert(flags == 2); // never remove player
    flags = 0;
    ++at<uint16_t>(titan.ch,0xb48);
    CaptureActor(titan.ch,false);
    assert(g_slotChanged);
    RemoveHere(g_ownedForm);
    assert(!flags);
    --at<uint16_t>(titan.ch,0xb48);
    assert(g_die.post({g_ownedForm,now,titan.ctl,titan.rec,g_ownedScout}));
    ++g_worldId;
    Transfer::Job old;
    assert(!g_die.take(titan.ch,old) && !g_credit.active && messages >= 3);
}
static void protection() {
    setup(Mode::Normal);
    auto& visible = at<uint32_t>(scout.ch,0xc8);
    auto& current = at<float>(scout.rec,0x3c);
    at<float>(scout.rec,0x38) = 100.f;
    visible = 62;
    current = 62.5f;
    g_parkedHealth.tick(scout.ch);
    assert(visible == 62 && current == 62.5f && !g_refills);
    g_drive = 1;
    g_parkedHealth.tick(scout.ch);
    g_parkedHealth.tick(scout.ch);
    assert(current > 100.f && g_refills == 1);
    g_drive = 0;
    g_parkedHealth.tick(scout.ch);
    assert(visible == 62 && current == 62.5f);
    current = 20;
    g_parkedHealth.tick(scout.ch);
    assert(current == 20);
    g_drive = 1;
    g_parkedHealth.tick(scout.ch);
    ++g_worldId;
    current = 8.f;
    g_parkedHealth.restore();
    assert(current == 8.f);
}
// The real worker and update paths share these slots with the incoming-hit
// filter. Model a normal contact and a direct HP change separately.
static bool blocks(uint8_t* victim) {
    return g_hitHooked && g_hit && g_hit->poise && g_hit->form == victim;
}
static void exitFrom(uint16_t type, bool guard = true, bool transformed = true) {
    setup(Mode::Normal);
    g_ownedForm = Identity(titan.ch);
    g_ownedForm.type = type;
    g_transformed = transformed;
    g_drive = 1;
    ParkScoutTeam(scout.ch);
    assert(scout.ch[0x20b] == 1 && g_scoutTeamSaved == 0);
    g_recovery.drivingHit(titan.ctl,nullptr);
    g_recovery.drivingHit(nullptr,scout.ctl);
    assert(!blocks(titan.ctl)); // Titan still takes enemy damage
    BeginScoutReturn(guard,scout.ctl);
    assert(!g_drive);
    g_recovery.drivingHit(titan.ctl,nullptr); // late Titan update
    g_recovery.clearDrivingHit(); // WakeScout
    g_transformed = 0;
    g_ownedScout = {}; // retirement can precede the first Scout update
    ScoutReturnTick(nullptr,false);
    assert(!scout.ch[0x20b] && g_scoutTeamSaved == -1);
}
static void recovery() {
    auto& visible = at<uint32_t>(scout.ch,0xc8);
    auto& current = at<float>(scout.rec,0x3c);
    visible = 44;
    current = 44.5f;
    assert(LeaveBody(741) && LeaveBody(710));
    for (auto type : {700,770,775}) {
        assert(!LeaveBody(type));
        exitFrom((uint16_t)type);
        assert(g_recovery.left == 6000 && blocks(scout.ctl) && !blocks(titan.ctl));
        now += 40000; // paused
        ScoutReturnTick(nullptr,false);
        assert(g_recovery.left == 6000);
        busy = true;
        ScoutReturnTick(scout.ch,false);
        assert(g_recovery.drain);
        busy = false;
        const int previously = drained;
        ScoutReturnTick(scout.ch,false);
        ScoutReturnTick(scout.ch,false);
        assert(!g_recovery.drain && drained == previously + 1);
        ++g_hit->n;
        visible = 4; current = 4.5f;
        ScoutReturnTick(scout.ch,true);
        assert(current == 44.5f && visible == 44);
        combatTime += 5999;
        ScoutReturnTick(nullptr,false);
        assert(g_recovery.left == 1 && blocks(scout.ctl));
        ++combatTime;
        ScoutReturnTick(nullptr,false); // expire even without a character update
        assert(!g_recovery.left && !g_hit->poise && !g_hit->form && !g_hit->scout);
    }
    g_colossalCollapse = 1;
    assert(LeaveBody(770));
    g_colossalCollapse = 0;
    combatTime = UINT32_MAX - 67;
    exitFrom(710);
    assert(g_recovery.left == 4000 && blocks(scout.ctl));
    combatTime += 1000;
    ScoutReturnTick(scout.ch,false);
    assert(g_recovery.left == 3000);
    visible = 80; current = 80;
    ScoutReturnTick(scout.ch,true);
    visible = 20; current = 20;
    ScoutReturnTick(scout.ch,false);
    assert(current == 80 && visible == 80); // preserve healing
    auto& ctl = at<uint8_t*>(scout.ch,0xb00);
    ctl = nullptr;
    ScoutReturnTick(nullptr,false);
    assert(g_recovery.left && !blocks(scout.ctl));
    Synthetic rebuilt(2,true);
    ctl = rebuilt.ctl;
    at<float>(rebuilt.rec,0x38) = 100;
    at<float>(rebuilt.rec,0x3c) = 40;
    ScoutReturnTick(scout.ch,false);
    assert(blocks(rebuilt.ctl) && !blocks(scout.ctl));
    assert(at<float>(rebuilt.rec,0x3c) == 40); // never copy across records
    ctl = scout.ctl;
    g_recovery.cancel(true); // unhook/next shift
    assert(!g_recovery.left && !blocks(rebuilt.ctl));
    exitFrom(741);
    ++at<uint16_t>(scout.ch,0xb48);
    ScoutReturnTick(nullptr,false);
    assert(!g_recovery.left && !blocks(scout.ctl));
    --at<uint16_t>(scout.ch,0xb48);
    exitFrom(741);
    ++g_worldId;
    ScoutReturnTick(nullptr,false);
    assert(!g_recovery.left && !blocks(scout.ctl));
    exitFrom(741);
    g_recovery.cancel(false); // area exit
    assert(!g_recovery.left);
    exitFrom(741,false);
    assert(!g_recovery.left && !blocks(scout.ctl));
    exitFrom(741,true,false); // failed entry
    assert(!g_recovery.left);
    g_sceneCut = 2;
    exitFrom(741);
    assert(!g_recovery.left);
    g_sceneCut = 0;
    g_exitSeconds = 0;
    exitFrom(741);
    assert(!g_recovery.left);
    g_exitSeconds = 4;
    g_hitHooked = false;
    exitFrom(741);
    assert(g_recovery.left && !blocks(scout.ctl));
    ScoutReturnTick(scout.ch,false);
    visible = 13; current = 13;
    ScoutReturnTick(scout.ch,true);
    assert(visible == 80 && current == 80);
    current = 0;
    visible = 0;
    ScoutReturnTick(scout.ch,true);
    assert(!g_recovery.left && !visible && !current); // no resurrection
    g_hitHooked = true;
    current = 50; visible = 50;
    exitFrom(741);
    ScoutReturnTick(scout.ch,false);
    current = 0; // HP record can be depleted before the displayed value
    ScoutReturnTick(scout.ch,true);
    assert(!g_recovery.left && !blocks(scout.ctl) && !current);
    current = 50; visible = 50;
    exitFrom(741);
    at<uint64_t>(scout.ctl,0xb8) = 1ull << 50;
    ScoutReturnTick(scout.ch,false);
    assert(!g_recovery.left && !blocks(scout.ctl));
    at<uint64_t>(scout.ctl,0xb8) = 0;
}
static void healing() {
    setup(Mode::Normal);
    auto& visible = at<uint32_t>(scout.ch,0xc8);
    auto& current = at<float>(scout.rec,0x3c);
    at<float>(scout.rec,0x38) = 200.f;
    current = 50; visible = 25;
    g_drive = 1;
    g_parkedHealth.tick(scout.ch);
    assert(current == 1000000.f && visible == 100);
    combatTime += 15000;
    now += 80000; // most wall time was spent paused
    g_drive = 0;
    at<uint8_t*>(scout.ch,0xb00) = nullptr;
    g_parkedHealth.tick(scout.ch);
    combatTime += 1700;
    at<uint8_t*>(scout.ch,0xb00) = scout.ctl;
    g_parkedHealth.tick(scout.ch);
    assert(current == 80 && visible == 40); // 15%, using each max independently
    current = 30; visible = 15;
    combatTime += 5000;
    g_parkedHealth.tick(scout.ch);
    assert(current == 30 && visible == 15); // ordinary human play
    g_drive = 1;
    g_parkedHealth.tick(scout.ch);
    combatTime += 90000;
    g_drive = 0;
    g_parkedHealth.tick(scout.ch);
    assert(current == 200 && visible == 100);
    g_scoutRegenPercent = 0;
    current = 60; visible = 30;
    g_drive = 1;
    g_parkedHealth.tick(scout.ch);
    combatTime += 40000;
    g_drive = 0;
    g_parkedHealth.tick(scout.ch);
    assert(current == 60 && visible == 30);
    g_scoutRegenPercent = 1;
    g_drive = 1;
    g_parkedHealth.tick(scout.ch);
    combatTime += 10000;
    current = 0; visible = 0;
    g_drive = 0;
    g_parkedHealth.tick(scout.ch);
    assert(current == 0 && !visible);
    current = 60; visible = 30;
    g_drive = 1;
    g_parkedHealth.tick(scout.ch);
    combatTime += 35000;
    g_parkedHealth.restore(); // leaving the area restores without bonus
    assert(current == 60 && visible == 30);
    g_drive = 0;
}
static void releaseDuringUpdate() {
    setup(Mode::Normal);
    auto& visible = at<uint32_t>(scout.ch,0xc8);
    auto& current = at<float>(scout.rec,0x3c);
    current = 60; visible = 30;
    g_drive = 1;
    g_transformed = 1;
    g_ownedForm = Identity(titan.ch);
    g_parkedHealth.tick(scout.ch);
    g_recovery.drivingHit(titan.ctl,scout.ctl);
    combatTime += 20000;
    BeginScoutReturn(true,scout.ctl);
    assert(blocks(scout.ctl));
    current = 200; // the game clamped parked HP in the last update
    ScoutReturnTick(scout.ch,true);
    assert(!g_recovery.record);
    g_parkedHealth.tick(scout.ch);
    ScoutReturnTick(scout.ch,false);
    assert(current == 100 && visible == 50);
    g_recovery.cancel(true);
}
static void visuals() {
    setup(Mode::Normal);
    g_drive = 1;
    auto& mask = at<uint32_t>(scout.model,0x380);
    auto& fade = at<float>(scout.display,0x28);
    HideScout(scout.ch);
    assert(!mask && fade == 0 && g_visibilityPending);
    HideScout(scout.ch);
    g_drive = 0;
    RestoreVisibilityTick();
    assert(mask == 42 && fade == 0.8f && !g_visibilityPending);
    g_drive = 1;
    HideScout(scout.ch);
    at<uint8_t*>(scout.inst,0x190) = other.display;
    at<uint8_t*>(scout.ref,0x28) = other.model;
    mask = 55; fade = 0.3f;
    ShowScout(true);
    assert(mask == 55 && fade == 0.3f); // detached gear belongs to another actor
    assert(at<float>(other.display,0x28) == 0.8f);
    HideScout(scout.ch);
    ++g_worldId;
    ShowScout(true);
    assert(!at<uint32_t>(other.model,0x380) && !g_visibilityPending); // no stale restores
}
static void campaign() {
    setup(Mode::Normal);
    g_worldTrace = 1;
    WorldFrame(now,10,true);
    ObserveWorld(scout.ch,2,true);
    ObserveWorld(other.ch,818,false);
    assert(SharedBank(24) && SharedBank(31));
    assert(g_worldEnemies == 1 && g_worldNear == 1 && g_worldSpecial == 1);
    WorldFrame(now+16,10,true);
    assert(!g_countFrame);
    now += 3001;
    assert(!SharedBank(31));
    ObserveWorld(other.ch,818,false);
    ++g_worldId;
    assert(!SharedBank(31));
}
int main() {
    transfer();
    lifetime();
    protection();
    recovery();
    healing();
    releaseDuringUpdate();
    visuals();
    campaign();
    std::puts("PASS: moving handoff, refunds, cleanup, Scout healing, exit shields, visuals and shared banks");
}
