#include "../src/endurance.h"
#include <cassert>
#include <initializer_list>
#include <cstdio>

int main() {
    BattleClock c;
    assert(!c.frame(0, false, true));
    assert(c.frame(10, true, false));
    assert(!c.frame(25, true, false) && c.elapsed == 15);
    c.frame(40, false, false);    // explicit pause
    assert(!c.frame(45, true, false) && c.elapsed == 15);
    assert(!c.frame(30000, true, false) && c.elapsed == 15);  // no ticks at all
    c.frame(30050, true, false);
    assert(c.elapsed == 65);
    c.frame(30070, false, true);
    assert(c.frame(30100, true, false) && c.elapsed == 65);
    c.frame(0xfffffff0u, true, false);
    c.frame(0x10, true, false);
    assert(c.elapsed == 97);

    ShiftBudget s;
    assert(s.duration == 90 && ShiftBudget::durationSetting(30, 1) == 90);
    assert(ShiftBudget::durationSetting(30, 2) == 30);
    assert(ShiftBudget::durationSetting(44, 1) == 44);
    assert(s.enter(false) && s.charges == 1 && !s.enter(false));
    assert(s.remaining == 90000);
    assert(s.advance(79999) == 0 && s.advance(1) == 10);
    assert(s.advance(1) == 0 && s.advance(4999) == 5);
    assert(s.advance(5000) == 0 && s.remaining == 0);
    s.leave(false);
    assert(s.waitSeconds() == 30 && !s.enter(true));
    s.advance(29999);
    assert(s.waitSeconds() == 1);
    s.advance(1);
    assert(s.enter(true) && s.charges == 0);
    s.advance(10000);
    s.leave(false);   // early Colossal exit, cannot switch away to bypass it
    assert(s.waitSeconds() == 90 && s.nextCharge() == 30000);
    s.advance(30000);
    assert(s.charges == 1 && s.waitSeconds() == 60 && !s.enter(false));
    s.advance(60000);
    assert(s.charges == 2 && s.waitSeconds() == 0 && !s.nextCharge());

    for (bool large : {false, true}) {
        s.reset();
        assert(s.enter(large));
        s.advance(90001);
        s.leave(true);     // knockout at timeout
        s.leave(false);    // duplicate exit cannot shorten penalty
        assert(s.waitSeconds() == (large ? 120 : 60));
        assert(s.charges == 1);
        s.advance(120000);
        assert(s.charges == 2 && s.waitSeconds() == 0);
    }
    s.capacity = 1;
    s.reset();
    assert(s.enter(false));
    s.leave(false);
    assert(s.waitSeconds() == 60 && s.charges == 0);
    s.advance(30100);
    assert(s.waitSeconds() == 30 && !s.enter(true));
    s.reset();
    assert(s.waitSeconds() == 0 && s.charges == 1);
    puts("PASS: active clock, pause, rollover, missions, warnings, charge and exit timing");
}
