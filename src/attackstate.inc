// What a blow does when the bank does not say it (or not well enough), by clip so that the game's own weapon twins of a state are covered too. mode 0: whatever the body or the weapon sweeps, 1: a shot along the heading,
// 2: everything around. weapon / make: the clip forms this weapon from `make` s on unless it is in his hand already.
struct HitInfo {
    int type, clip;
    float w0, w1;
    int mode;
    float reach;
    int wpn;
    float make;
    int drop;
}; // drop: weapons that leave his hands in this clip (1 hammer, 2 sword, 4 crossbow); the clips dissolve them, but only the AI's own script takes the flag away
static const HitInfo kHit[] = {
#include "hits.inc"
};
// A clip number is a place in the form's OWN animation set: 115985 is the War Hammer's leaping strike and the Female's punch. Builds 151-159 looked them up without the form, so every other form struck, and started its clips, at the War Hammer's times.
// A row may also name a state (its id) instead of a clip: the Beast's pick-ups and the throws they lead into carry the same clip number. w0 < 0: nothing is struck in this state, the blow comes in the one that follows it.
static const HitInfo* HitOf(int type, int clip, uint32_t id = 0) {
    const HitInfo* r = nullptr;
    for (const HitInfo& h : kHit)
        if (h.type == type) {
            if (id && (uint32_t)h.clip == id) return &h;
            if (h.clip == clip) r = &h;
        }
    return r;
}

static volatile LONG g_strikeOn = 1; // 0: only the game's own hit detection (script "strikes 0")
struct AtkRun {
    bool on;
    uint32_t id;
    float w0, w1;
    bool hit;
    int kind;
    uint32_t seen;
    DWORD start;
    float virt, lastClip, still, stop;
    int total;
    bool froze;
    float near_, side;
    bool dropped, none, open, hid, roar;
    bool sampled, moved, assisted, rejected, berserk;
};
static AtkRun g_run = {};
static MoveInput g_moveInput;
static MoveSequence g_combos[kMoves];
static volatile LONG g_moveHot = -1; // binding plus weapon set, never an old row index

#include "contact.h"
static Combat::Windows g_nodeWindows;
static bool g_winOpen = false; // the state NodeWindow looked at last strikes until it ends (charges, falls)
static bool NodeWindow(uint8_t* node, float* w0, float* w1) {
    g_winOpen = false;
    g_nodeWindows = {};
    __try {
        uint8_t* l = *(uint8_t**)(node + 0xf8);
        if (!l) return false;
        uint8_t** b = *(uint8_t***)(l + 8);
        uint8_t** e = *(uint8_t***)(l + 0x10);
        if (!b || e <= b || e - b > 64) return false;
        float lo = 1e9f, hi = -1.f;
        for (; b != e; ++b) {
            const float a = *(float*)(*b + 0x24);
            float z = *(float*)(*b + 0x28);
            g_nodeWindows.add(a, z);
            if (z - a > 5.f) z = -1.f;
            if (a >= 0.f && z < 0.f) g_winOpen = true;
            if (a >= 0.f && a < lo) lo = a;
            if (z > hi) hi = z;
        }
        if (lo > 1e8f) return false;
        *w0 = (std::max)(lo, 0.02f);
        *w1 = hi > lo ? hi : lo + 0.3f;
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
