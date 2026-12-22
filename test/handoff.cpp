// Exercise the worker's real handoff, cleanup and visibility paths using
// synthetic actors. Sleep advances mock game frames, with no Windows calls.
#include <cstdio>
#include <cstring>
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
static int BaseOf(int type) { return type; }
static bool IsCorpse(const uint8_t*) { return false; }
#include "../src/actors.inc"
static LONG g_protect = 1, g_refills;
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
    visuals();
    campaign();
    std::puts("PASS: moving handoff, failed shifts and refunds, controller changes, cleanup, visuals and shared banks");
}
