// Run the game's request/poll bridge with a fake busy loader and simulated
// pool frames. No Windows or game process required.
#include <cassert>
#include <cstdint>
#include <cstdio>
#include "../src/formload.h"

#include "mockwin.h"

alignas(16) static uint8_t manager[512], pool, player;
static DWORD now, area = 1;
static DWORD GetTickCount() { return now; }
static uint32_t WorldId() { return area; }
static LONG g_shifterType = 741, g_stablePlay = 1, g_drive, g_tfBusy;
static uint16_t g_natType, g_natGroup;
static bool g_poolHooked = true;
static int g_natStage, calls, models = 2;
static bool bank = true, nodes = true, fail;
static int NativeGroup(int type) { return type == 741 ? 24 : 21; }
static uint16_t TypeGroup(uint16_t t) { return (uint16_t)NativeGroup(t); }
static uint16_t ProfileOfType(uint16_t t) { return t; }
static uint8_t* Manager() { return manager; }
static int ModelsReady(uint16_t) { return models; }
struct Entry { bool found, loaded; };
static Entry FindEntry(uint8_t*,uint16_t) { return {bank,bank}; }
static bool BankLoaded(int) { return bank; }
static uint8_t* BankNodes(int,size_t* n) { *n = nodes ? 10 : 0; return nodes ? manager : nullptr; }
static void DoNativeLoad() {
    ++calls;
    assert(g_natType == g_shifterType && g_natGroup == NativeGroup(g_natType));
    g_natStage = fail ? 2 : 5;
}
static struct {
    bool read(Transfer::Sample& out, bool worker) {
        assert(!worker);
        out.id = {&player,&pool,area,12,0};
        return true;
    }
} g_scoutView;
static void CombatLog(const char*,...) {}
#include "../src/formload.inc"

int main() {
    using namespace Transfer;
    Actor scout = {&player,&pool,area,12,0};
    assert(g_autoPreload && !g_queuedShift.active());
    RequestForm(scout,false);
    FormLoadTick(&pool,now);
    assert(FormStatus(scout) == LoadResult::Ready && !calls); // warm
    assert(Resident(741,24));
    nodes = false;
    assert(!Resident(741,24)); // a placeholder bank is insufficient
    nodes = true;
    InvalidateForm();
    bank = false;
    assert(!Resident(741,24));
    RequestForm(scout,false);
    g_stablePlay = 0;
    FormLoadTick(&pool,now);
    g_stablePlay = 1; g_tfBusy = 1;
    FormLoadTick(&pool,now+=100);
    g_tfBusy = 0; g_drive = 1;
    FormLoadTick(&pool,now+=100);
    g_drive = 0; manager[0xb4] = 0x02;
    FormLoadTick(&pool,now+=100);
    assert(!calls && FormStatus(scout) == LoadResult::Loading);
    manager[0xb4] = 0;
    FormLoadTick(&pool,now+=100);
    assert(calls == 1);
    for (int i=0; i<10; ++i) {
        RequestForm(scout,true);
        FormLoadTick(&pool,now+=100);
    }
    assert(calls == 1 && FormStatus(scout) == LoadResult::Loading);
    bank = true; models = 1;
    FormLoadTick(&pool,now+=100);
    assert(FormStatus(scout) == LoadResult::Loading);
    FormLoadTick(&pool,now+=6000);
    assert(FormStatus(scout) == LoadResult::Ready && calls == 1);

    g_shifterType = 710;
    RequestForm(scout,false);
    FormLoadTick(&pool,now+=500);
    assert(calls == 2 && FormStatus(scout) == LoadResult::Loading);
    ++area;
    FormLoadTick(&pool,now+=100);
    assert(!g_formPending && FormStatus(scout) == LoadResult::Idle);
    scout.world = area;
    RequestForm(scout,false);
    FormLoadTick(&pool,now+=45000);
    assert(FormStatus(scout) == LoadResult::Failed);
    RequestForm(scout,false);
    assert(!g_formPending);
    RequestForm(scout,true); // manual retry
    fail = true;
    FormLoadTick(&pool,now);
    assert(FormStatus(scout) == LoadResult::Failed && calls == 3);
    assert(g_shifterType == 710 && !g_formLock);
    std::puts("PASS: warm resources, busy loader, no duplicate requests, area cancellation, retries and timeout");
}
