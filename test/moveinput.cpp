#include <cassert>
#include <cstdio>
#include <cstring>
#include <initializer_list>
static constexpr int VK_LBUTTON = 1, VK_RBUTTON = 2, VK_SPACE = 32;
#include "../src/moveinput.h"
#include "../src/contact.h"

static bool frame(MoveInput& input, const FormAtk* form, uint32_t buttons, int key = 0, bool focus = true,
                  unsigned generation = 0) {
    bool keyboard = false;
    input.frame(form, focus, buttons, generation, [&](int vk) { return key == vk; }, keyboard);
    return keyboard;
}

static void buttons() {
    int rows = 0;
    for (const FormAtk& form : kAtk) {
        const FormAtk* f = &form;
        for (int i = 0; i < kMoves && f->m[i].vk; ++i) {
            const AtkMove& move = f->m[i];
            ++rows;
            const uint32_t mask = PadOf(move.vk);
            assert(mask && !(mask & (PB_L3 | PB_R3 | PB_A)));
            assert(std::strcmp(PadName(mask, 1), "?") && std::strcmp(PadName(mask, 2), "?"));
            assert(move.ids[0] && move.kind >= 1 && move.kind <= 5);
            assert(std::strlen(move.name) && std::strlen(move.name) <= 22);
            for (int j = 0; j < i; ++j) {
                assert(mask != PadOf(f->m[j].vk));
                assert(std::strcmp(move.name, f->m[j].name));
            }
            assert(HighlightRow(f, HighlightKey(f, i)) == i);
            MoveInput m;
            frame(m, f, mask);
            assert(m.ready() && m.take(f) == i + 1);
            frame(m, f, mask);
            frame(m, f, mask ^ PB_LT);
            frame(m, f, mask);
            assert(!m.ready()); // modifier only, no extra attack
            frame(m, f, 0);
            frame(m, f, PB_L3 | mask);
            frame(m, f, mask);
            assert(!m.ready()); // ending selection must not attack
            assert(frame(m, f, 0, move.vk) && m.take(f) == i + 1);
            assert(!frame(m, f, 0, move.vk) && !m.ready());
            if (move.kind == 4) assert(IsBerserk(f->type, move.vk) || std::strstr(move.name, "no hit"));
            if (move.kind == 5) assert(std::strstr(move.name, "Equip"));
            if (std::strstr(move.name, "tap again")) assert(move.ids[1]);
            if (std::strstr(move.name, "legs")) assert(Combat::MoveFor(move.ids[0]) == Combat::Low);
            if (std::strstr(move.name, "stagger"))
                assert(Combat::RamMove(move.ids[0]) || Combat::MoveFor(move.ids[0]) == Combat::Grapple ||
                       move.ids[0] == 435300 || move.ids[0] == 894983249);
        }
    }
    assert(rows == 126);
    std::printf("PASS: %d move bindings, controller labels, modifier edges and keyboard presses\n", rows);
}

static void changingWeapons() {
    MoveInput input;
    const FormAtk *bare = FormMoves(780, 0), *hammer = FormMoves(780, 1);
    const FormAtk *sword = FormMoves(780, 2), *bow = FormMoves(780, 3);
    assert(bare && hammer && sword && bow);
    frame(input, bare, PB_B);
    assert(input.take(hammer) == MoveRow(hammer, 'R') + 1);
    assert(MoveRow(hammer, 'R') != MoveRow(bare, 'R'));
    assert(HighlightRow(hammer, HighlightKey(bare, MoveRow(bare, 'R'))) == -1);
    frame(input, hammer, PB_B);
    assert(!input.ready());
    frame(input, bare, PB_RB);
    assert(input.ready() && input.take(hammer) == 0); // spear gone, never use unrelated row
    frame(input, bow, PB_UP);
    frame(input, bow, PB_UP, 0, false);
    frame(input, bow, PB_UP);
    assert(!input.ready());
    frame(input, sword, PB_X, 0, true, 1);
    assert(!input.ready()); // held on reconnect
    frame(input, sword, 0, 0, true, 1);
    frame(input, sword, PB_X, 0, true, 1);
    assert(input.ready() && input.take(sword) == 1);
    input.script(3);
    assert(input.take(hammer) == 3 && !input.ready());
}

static void combo() {
    const auto& f = *FormMoves(741, 0);
    const uint32_t first = f.m[0].ids[0], second = f.m[0].ids[1];
    MoveSequence step;
    uint32_t id = 0;
    auto any = [](uint32_t) { return 1u; };
    assert(step.choose(f, 0, 50, id, any) && id == first);
    assert(!step.choose(f, 0, 90, id, [](uint32_t) { return 0u; }));
    assert(step.choose(f, 0, 100, id, any) && id == second);
    assert(step.choose(f, 0, 120, id, [&](uint32_t v) { return v == second ? 3u : 0u; }) == 3);
    assert(id == second);
    assert(step.choose(f, 0, 160, id, any) && id == first);
    assert(step.choose(f, 0, 5000, id, any) && id == first);
    const auto& other = *FormMoves(710, 0);
    assert(step.choose(other, 0, 5100, id, any) && id == other.m[0].ids[0]);
    assert(IsBerserk(741, '2') && !IsBerserk(741, '1') && !IsBerserk(710, '2'));
}
int main() {
    buttons();
    changingWeapons();
    combo();
}
