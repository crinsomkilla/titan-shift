// Use the real attack controller with fake requests, state records and
// animation clocks. No game assets, files, graphics or process access.
#include "mockwin.h"
#include "../src/contact.h"
#include <algorithm>
#include <vector>
#include <cstring>
#include <cmath>
#include <cstdio>
#include <string>
#include <cstdarg>
static constexpr int VK_LBUTTON = 1, VK_RBUTTON = 2, VK_SPACE = 32;
#include "../src/moveinput.h"
alignas(16) static uint8_t scout[3600], node[512], slot[512], tn[512], idle[512], l[64], part[3][64];
static uint8_t* entries[3] = {part[0], part[1], part[2]};
static uint32_t gameTime = 12000, pad = 0, g_attackId = 0;
static LONG g_runOn, g_jumping, g_scrKey, g_scrAttack, g_traceCombat = 1, g_roarAsk, g_atkForce, g_camRun,
                                                       g_blowId, g_padUi, g_padGeneration, g_combatNotice;
static DWORD g_noticeUntil;
static uint8_t* g_playerChar;
static float g_atkReach = 1, g_askStart, g_glideT, g_head[2], g_lunge, g_pace, g_speedNow, g_vel[2],
             g_glide[2];
static float* g_openW;
static bool g_headDone, g_atkActive;
static int g_atkSavedTeam, berserkCalls = 0, calls = 0, lastMode = -1, clip = 9500;
static uint32_t fail = 0;
static float ct;
static std::string logs;
static Combat::MissTrace g_miss;
static Combat::Windows g_realWindows;
static const char* const kCombatText[] = {"", "Left", "Right", "Leg", "Leg", "Head", "Body", "Nape"};
static DWORD GetTickCount() {
    return gameTime;
}
static DWORD CombatNow() {
    return gameTime;
}
static int BaseOf(int type) {
    return type;
}
static int NativeGroup(int) {
    return 1;
}
static float BerserkReach() {
    return 1;
}
static float BerserkSpeed() {
    return 1;
}
static bool ChooseHeading(uint8_t*, float, bool = false) {
    return false;
}
static bool GameHasFocus() {
    return true;
}
static int GetAsyncKeyState(int) {
    return 0;
}
static int LayoutVk(int key) {
    return key;
}
static uint32_t PadDown() {
    return pad;
}
static void SetTeam(uint8_t*, int) {
}
static void ClearTarget(uint8_t*) {
}
static void FlyTick(uint8_t*) {
}
static void AimFrame(uint8_t*, float) {
}
static void Shake(float) {
}
static void WpnHide(uint8_t*, int) {
}
static float FormH() {
    return 1700;
}
static float ClipT(uint8_t*) {
    return ct;
}
static void CombatLog(const char* fmt, ...) {
    char buffer[900];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(buffer, sizeof(buffer), fmt, ap);
    va_end(ap);
    logs += buffer;
}
static void BerserkStart() {
    ++berserkCalls;
}
static uint64_t FindTransitionTo(uint8_t*, uint32_t id) {
    if (fail && fail == id) return 0;
    *(uint32_t*)node = id;
    *(int*)(node + 4) = clip;
    *(uint8_t**)(tn + 0xd8) = node;
    return (uint64_t)tn;
}
static void AskT(uint8_t* s, uint64_t) {
    *(uint8_t**)s = node;
}
static int StrikeAround(uint8_t*, float, int mode, const float*, bool, float t) {
    assert(t >= 0);
    ++calls;
    lastMode = mode;
    return 0;
}
static bool NodeRoar(uint8_t*, float*, float*) {
    return false;
}
#include "../src/attackstate.inc"
static LONG g_wpn;
static void WpnDrop(uint8_t*, int, int take) {
    g_wpn = take;
}
#include "../src/attackplay.inc"

static void reset(int type, int wpn = 0, int video = 9500) {
    ct = 0;
    g_run = {};
    g_moveInput = {};
    g_moveHot = -1;
    g_padUi = 1;
    g_askStart = -1.f;
    g_glideT = 1.f;
    g_headDone = false;
    g_openW = nullptr;
    g_noticeUntil = 0;
    g_combatNotice = 0;
    g_wpn = wpn;
    clip = video;
    calls = 0;
    lastMode = -1;
    fail = 0;
    for (auto& combo : g_combos) combo = {};
    *(uint16_t*)(scout + 0x44) = (uint16_t)type;
    *(uint8_t**)slot = idle;
    *(int*)(idle + 4) = 5050;
    *(uint8_t**)(node + 0xf8) = l;
    *(uint8_t***)(l + 8) = entries;
    *(uint8_t***)(l + 0x10) = entries + 2;
    *(float*)(part[0] + 0x24) = .40f;
    *(float*)(part[0] + 0x28) = .55f;
    *(float*)(part[1] + 0x24) = .80f;
    *(float*)(part[1] + 0x28) = .95f;
    logs = "";
}
static bool poll(uint32_t buttons, float time = 0, bool staggered = false) {
    ct = time;
    pad = buttons;
    gameTime += 33;
    return AttackFrame(slot, scout, .033f, false, staggered);
}
int main() {
    int records = 0;
    for (const auto& f : kAtk)
        for (int i = 0; i < kMoves && f.m[i].vk; ++i) {
            reset(f.type > 1000 ? 780 : f.type, f.type > 1000 ? f.type - 7800 : 0);
            assert(poll(PadOf(f.m[i].vk)));
            assert(g_run.id == f.m[i].ids[0] && g_run.kind == f.m[i].kind && g_run.on);
            assert(g_runOn && g_padUi == 1 && std::isfinite(g_askStart) && g_glideT == 0.f);
            if (g_run.kind >= 4) assert(g_lunge == 0.f);
            assert(HighlightRow(&f, g_moveHot) == i);
            assert(logs.find(f.m[i].name) != std::string::npos);
            poll(PadOf(f.m[i].vk), .1f);
            assert(!g_moveInput.ready());
            poll(0, .23f, true);
            assert(!g_run.on && !g_runOn && g_headDone && g_moveHot == -1);
            ++records;
        }
    assert(records == 126 && berserkCalls == 1);
    reset(741);
    poll(PB_X);
    assert(g_realWindows.count == 2);
    poll(PB_X | PB_LT, .1f);
    poll(PB_X, .55f);
    poll(0, 1.4f);
    assert(!g_moveInput.ready());
    reset(700);
    poll(PB_B);
    poll(0, 3.59f);
    assert(calls == 0);
    poll(0, 3.72f);
    assert(calls == 1 && lastMode == 2);
    poll(0, 5.99f);
    assert(calls == 2);
    poll(0, 6.1f);
    assert(calls == 2);
    poll(0, 6.12f);
    assert(calls == 2);
    reset(730);
    poll(PB_LEFT);
    assert(g_run.none);
    poll(0, 1.5f);
    assert(!calls);
    *(uint32_t*)node = 434810;
    poll(0, .05f);
    poll(0, 5.61f);
    assert(!calls);
    poll(0, 5.95f);
    assert(calls == 1 && lastMode == 4);
    poll(0, 6.00f);
    assert(calls == 1);
    reset(780, 0, 115987);
    poll(PB_UP);
    assert(g_run.kind == 5);
    poll(PB_B, 1.f);
    assert(g_moveInput.ready());
    poll(0, 3.5f);
    assert(g_wpn == 1);
    assert(g_run.id == 1368696913u && g_run.kind == 3 && g_run.on);
    reset(741);
    fail = 1433687200u;
    assert(poll(PB_X) && g_run.id == 2004165324u);
    reset(741);
    fail = 485575431u;
    assert(!poll(PB_Y) && g_combatNotice == -2);
    reset(741);
    poll(PB_Y);
    *(uint8_t**)slot = idle;
    gameTime += 800;
    assert(!poll(0, .60f) && !g_run.on && !calls);
    reset(741);
    poll(PB_RIGHT);
    assert(berserkCalls == 1);
    g_run.rejected = true;
    assert(!poll(0, .1f) && !g_run.on && !calls && berserkCalls == 1);
    reset(741);
    poll(PB_Y);
    poll(0, .44f);
    *(uint8_t**)slot = idle;
    gameTime += 300;
    const int old = calls;
    poll(0, .72f);
    assert(!g_run.on && old == calls);
    puts("PASS: 126 actions end to end with synthetic animation nodes, state timing, queued swap, rejected "
         "requests, interruptions, area and throw");
}
