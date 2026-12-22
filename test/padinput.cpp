#include "../src/padinput.h"
#include <algorithm>
#include <cassert>
#include <cstdio>

static constexpr uint32_t sticks = PB_L3 | PB_R3;
static constexpr uint32_t xbox = sticks | PB_LB | PB_RB;

static void buttonOrders() {
    // Check all 24 orders of pressing the buttons and all 24 release orders.
    uint32_t down[] = { PB_LB, PB_RB, PB_L3, PB_R3 };
    do {
        uint32_t up[] = { PB_LB, PB_RB, PB_L3, PB_R3 };
        do {
            PadInput p;
            uint32_t now = 0, raw = 0;
            p.poll(now, 0, 1, true, false);
            for (uint32_t key : down) {
                raw |= key;
                const uint32_t hide = p.poll(++now, raw, 1, true, false);
                if (raw != xbox) {
                    assert(!hide && p.buttons(now) == raw && !p.consume(now, true));
                } else {
                    assert(hide == xbox && !p.buttons(now));
                }
            }
            for (uint32_t key : up) {
                raw &= ~key;
                const uint32_t hide = p.poll(++now, raw, 1, true, false);
                assert(!(raw & ~hide) && !p.buttons(now));
            }
            // The worker was busy collecting characters for the entire tap.
            assert(p.consume(now + 270, true));
            assert(!p.consume(now + 271, true));
        } while (std::next_permutation(up, up + 4));
    } while (std::next_permutation(down, down + 4));
}

int main() {
    buttonOrders();
    PadInput p;
    p.poll(0, 0, 1, true, false);
    assert(!p.poll(1, sticks, 1, true, false)); // Xbox two-stick input goes to the game
    assert(!p.consume(2, true));
    assert(p.poll(3, xbox | PB_A, 1, true, false) == xbox);
    assert(p.consume(3, true));
    p.poll(4, xbox, 1, true, false);
    p.poll(5, xbox & ~PB_RB, 1, true, false);
    p.poll(6, xbox, 1, true, false);
    assert(!p.consume(7, true));              // held chord and bumper bounce
    p.poll(8, PB_LB | PB_A, 1, true, true);
    p.poll(9, PB_LB | PB_A, 1, true, false);
    assert(!p.buttons(9));                    // no accidental LB attack or A jump
    p.poll(10, PB_LB, 1, true, false);
    p.poll(11, PB_LB | PB_A, 1, true, false);
    assert(p.buttons(11) == PB_A);
    p.poll(12, 0, 1, true, false);
    p.poll(13, PB_LB, 1, true, false);
    assert(p.buttons(13) == PB_LB);
    p.poll(14, xbox, 1, true, false);
    assert(p.consume(15, true));              // released grip re-arms the next press

    p.poll(16, 0, 1, true, false);
    p.poll(17, xbox, 1, true, false);
    p.disconnect();
    assert(!p.live(17) && !p.consume(17, true));
    p.poll(18, xbox, 1, true, false);         // reconnect with the buttons still down
    assert(!p.consume(19, true));
    p.poll(20, 0, 1, true, false);
    p.poll(21, xbox, 1, true, false);
    p.poll(22, 0, 1, false, false);           // lost focus between poll and worker
    p.poll(23, xbox, 1, true, false);
    assert(!p.consume(24, true));
    p.poll(25, 0, 1, true, false);
    p.poll(26, xbox, 1, true, true);          // pressed during a transformation
    p.poll(27, xbox, 1, true, false);
    assert(!p.consume(28, true));
    p.poll(29, 0, 1, true, false);
    p.poll(30, xbox, 1, true, false);
    assert(!p.consume(31, false) && !p.consume(32, true));

    p.poll(40, 0, 1, true, false);
    p.poll(50, xbox, 1, true, false);
    assert(!p.consume(350, true));            // controller stopped polling
    p.poll(360, 0, 1, true, false);
    p.poll(370, xbox, 1, true, false);
    p.poll(580, 0, 1, true, false);
    p.poll(800, 0, 1, true, false);
    assert(!p.consume(870, true));            // polling resumed but the request expired

    p.disconnect();
    p.poll(0xfffffff0u, 0, 2, true, false);
    assert(p.poll(0xfffffff8u, sticks, 2, true, false) == sticks); // PlayStation
    p.poll(0xfffffffeu, 0, 2, true, false);
    assert(p.consume(10, true));              // Windows tick wrap
    p.disconnect();
    p.poll(0xffffffffu, 0, 1, true, false);
    p.poll(0, xbox, 1, true, false);
    assert(p.consume(0, true));
    std::puts("Controller input tests passed");
}
