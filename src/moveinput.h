#pragma once
#include "padinput.h"

// The controls list, physical press detection and queued move all use the
// same binding. War Hammer changes the number and order of rows per weapon.
struct AtkMove {
    int vk;
    const char* key;
    const char* name;
    int kind;
    uint32_t ids[6];
};
static constexpr int kMoves = 20;
struct FormAtk {
    int type;
    float reach;
    AtkMove m[kMoves];
};
static const FormAtk kAtk[] = {
#include "attacks.inc"
};
struct Binding {
    int key;
    uint32_t buttons;
};
static constexpr Binding kAttackBindings[] = {
    {VK_LBUTTON, PB_X},   {VK_RBUTTON, PB_Y},    {'Q', PB_LB},         {'E', PB_RB},
    {'R', PB_B},          {'F', PB_RT},          {'C', PB_DOWN},       {'X', PB_UP},
    {'1', PB_LEFT},       {'2', PB_RIGHT},       {'3', PB_LT | PB_X},  {'4', PB_LT | PB_Y},
    {'5', PB_LT | PB_B},  {'6', PB_LT | PB_LB},  {'7', PB_LT | PB_RB}, {'8', PB_LT | PB_RT},
    {'9', PB_LT | PB_UP}, {'0', PB_LT | PB_DOWN}};
inline uint32_t PadOf(int vk) {
    if (vk == VK_SPACE) return PB_A;
    for (const Binding& b : kAttackBindings)
        if (b.key == vk) return b.buttons;
    return 0;
}
inline const char* PadName(uint32_t b,
                           int fam) { // \1 .. \4: square, triangle, circle, cross (drawn as shapes)
    const bool ps = fam == 2;
    switch (b) {
    case PB_X:
        return ps ? "\1" : "X";
    case PB_Y:
        return ps ? "\2" : "Y";
    case PB_B:
        return ps ? "\3" : "B";
    case PB_A:
        return ps ? "\4" : "A";
    case PB_LB:
        return ps ? "L1" : "LB";
    case PB_RB:
        return ps ? "R1" : "RB";
    case PB_LT:
        return ps ? "L2" : "LT";
    case PB_RT:
        return ps ? "R2" : "RT";
    case PB_UP:
        return "D-UP";
    case PB_DOWN:
        return "D-DOWN";
    case PB_LEFT:
        return "D-LEFT";
    case PB_RIGHT:
        return "D-RIGHT";
    }
    // Immutable legends can be read by the HUD and the diagnostic log
    // concurrently, including when the move list is rebuilt mid-attack.
    switch (b) {
    case PB_LT | PB_X:
        return ps ? "L2+\1" : "LT+X";
    case PB_LT | PB_Y:
        return ps ? "L2+\2" : "LT+Y";
    case PB_LT | PB_B:
        return ps ? "L2+\3" : "LT+B";
    case PB_LT | PB_LB:
        return ps ? "L2+L1" : "LT+LB";
    case PB_LT | PB_RB:
        return ps ? "L2+R1" : "LT+RB";
    case PB_LT | PB_RT:
        return ps ? "L2+R2" : "LT+RT";
    case PB_LT | PB_UP:
        return ps ? "L2+D-UP" : "LT+D-UP";
    case PB_LT | PB_DOWN:
        return ps ? "L2+D-DOWN" : "LT+D-DOWN";
    default:
        return "?";
    }
}
inline const FormAtk* FormMoves(int base, int weapon) {
    const int set = base == 780 && weapon >= 1 && weapon <= 3 ? 7800 + weapon : base;
    for (const FormAtk& form : kAtk)
        if (form.type == set) return &form;
    return nullptr;
}
inline int MoveRow(const FormAtk* form, int vk) {
    for (int i = 0; form && i < kMoves && form->m[i].vk; ++i)
        if (form->m[i].vk == vk) return i;
    return -1;
}
inline bool IsBerserk(int type, int key) {
    return type == 741 && key == '2';
}
inline int HighlightKey(const FormAtk* f, int row) {
    if (!f || row < 0 || row >= kMoves || !f->m[row].vk) return -1;
    return (f->type << 8) | f->m[row].vk;
}
inline int HighlightRow(const FormAtk* f, int key) {
    return f && key > 0 && f->type == (key >> 8) ? MoveRow(f, key & 255) : -1;
}

struct MoveInput {
    uint32_t pad = 0, keys = 0, generation = 0;
    bool focused = true;
    int queued = 0, scripted = 0;
    void clear() { queued = scripted = 0; }
    bool ready() const { return queued || scripted; }
    void script(int row) {
        queued = 0;
        scripted = row;
    }
    int take(const FormAtk* form) {
        const int index = scripted ? scripted : MoveRow(form, queued) + 1;
        clear();
        return index; // one-based, zero means the button is unavailable now
    }
    template <typename Held>
    void frame(const FormAtk* form, bool focus, uint32_t now, uint32_t device, Held held, bool& keyboard) {
        const bool reconnect = device != generation;
        if (!focus || reconnect) clear();
        // Only the physical action button has a rising edge. Pressing or
        // releasing LT or LS while holding X must not invent another move.
        const uint32_t edge = focus && focused && !reconnect && !(now & PB_L3) ? now & ~pad : 0;
        uint32_t kb = 0, bit = 1;
        for (const Binding& b : kAttackBindings) {
            if (focus && held(b.key)) kb |= bit;
            const bool key = focused && (kb & bit) && !(keys & bit);
            const bool button = (edge & (b.buttons & ~PB_LT)) && !((now ^ b.buttons) & PB_LT);
            if ((key || button) && MoveRow(form, b.key) >= 0) {
                queued = b.key;
                scripted = 0;
                keyboard = key;
            }
            bit <<= 1;
        }
        focused = focus;
        pad = now;
        keys = kb;
        generation = device;
    }
};

// Try only alternative clips on this same button. Advance the combo
// after the game offers a transition. A failed attempt consumes no step.
struct MoveSequence {
    unsigned next = 0;
    uint32_t last = 0;
    int set = 0;
    template <typename Find>
    uint64_t choose(const FormAtk& form, int row, uint32_t now, uint32_t& id, Find transition) {
        const AtkMove& m = form.m[row];
        unsigned n = 0;
        while (n < 6 && m.ids[n]) ++n;
        const unsigned start = form.type == set && now - last <= 2500u ? next : 0;
        for (unsigned i = 0; i < n; ++i) {
            const unsigned k = (start + i) % n;
            id = m.ids[k];
            const uint64_t t = transition(id);
            if (t) {
                next = (k + 1) % n;
                last = now;
                set = form.type;
                return t;
            }
        }
        return 0;
    }
};
