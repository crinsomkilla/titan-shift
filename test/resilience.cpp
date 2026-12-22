#include "../src/resilience.h"
#include <cassert>
#include <cmath>
#include <cstdio>

using namespace Resilience;
static bool near(float a, float b) { return std::fabs(a - b) < 0.001f; }
static Contacts source(uintptr_t id, float power = 1.f) {
    Contacts result = {};
    result.add(id, power);
    return result;
}
static void pursuitTests() {
    assert(OrdinaryTitan(400, 101, false, false));
    assert(OrdinaryTitan(699, 101, false, false));
    assert(!OrdinaryTitan(399, 101, false, false));
    assert(!OrdinaryTitan(696, 101, false, false));
    assert(!OrdinaryTitan(741, 101, false, false));
    assert(!OrdinaryTitan(512, 24, false, false));
    assert(!OrdinaryTitan(512, 101, true, false));
    assert(!OrdinaryTitan(512, 101, false, true));

    using Action = Pursuit::Action;
    using Focus = Pursuit::Focus;
    Pursuit p = {};
    float enemy[3] = {1000, 0, -3000};
    float form[3] = {7500, 0, -3000};
    const float radius = 6500.f;
    assert(p.update(0, Focus::Idle, 0, enemy, form) == Action::None);
    assert(p.update(0, Focus::Other, radius, enemy, form) == Action::None);
    assert(p.update(0, Focus::Form, radius, enemy, nullptr) == Action::None);
    form[1] = 2500;
    assert(p.update(0, Focus::Idle, radius, enemy, form) == Action::None);
    form[1] = 0;
    assert(p.update(0, Focus::Idle, radius, enemy, form) == Action::Request);
    p.confirm(false, enemy);
    assert(!p.anchored && !p.assigned);
    assert(p.update(1499, Focus::Idle, radius, enemy, form) == Action::None);
    assert(p.update(1500, Focus::Idle, radius, enemy, form) == Action::Request);
    p.confirm(true, enemy);
    assert(p.assigned && p.anchored);

    // A chase stays lively at the edge of sight, then ends even if a moving
    // player keeps just ahead. Repeated requests cannot relocate the origin.
    enemy[0] = 7000;
    form[0] = 10750;
    assert(p.update(1600, Focus::Form, radius, enemy, form) == Action::None);
    form[0] += 1;
    assert(p.update(1700, Focus::Form, radius, enemy, form) == Action::Release);
    assert(p.update(4000, Focus::Idle, radius, enemy, form) == Action::None);
    form[0] = 7300;
    assert(p.update(4100, Focus::Idle, radius, enemy, form) == Action::Request);
    p.confirm(true, enemy);
    enemy[0] = 7501;
    assert(p.update(4200, Focus::Form, radius, enemy, form) == Action::Release);
    assert(p.update(9000, Focus::Idle, radius, enemy, form) == Action::None);

    // A changed game target disowns the assignment. An independently chosen
    // shifter target stays with the game, even at the end of a shift.
    enemy[0] = 5000;
    assert(p.update(9100, Focus::Idle, radius, enemy, form) == Action::Request);
    p.confirm(true, enemy);
    assert(p.update(9200, Focus::Other, radius, enemy, nullptr) == Action::None);
    assert(!p.assigned);
    assert(p.update(9300, Focus::Form, radius, enemy, nullptr) == Action::None);
    assert(p.update(11000, Focus::Idle, radius, enemy, form) == Action::Request);
    p.confirm(true, enemy);
    assert(p.update(11001, Focus::Form, radius, enemy, nullptr) == Action::Release);
    assert(p.update(11002, Focus::Form, radius, enemy, nullptr) == Action::None);

    Pursuit wrap = {};
    assert(wrap.update(UINT32_MAX - 1000, Focus::Idle, radius, enemy, form) == Action::Request);
    wrap.confirm(false, enemy);
    assert(wrap.update(498, Focus::Idle, radius, enemy, form) == Action::None);
    assert(wrap.update(499, Focus::Idle, radius, enemy, form) == Action::Request);
}
int main() {
    pursuitTests();
    const Rules cfg = {};
    State normal = {};
    assert(normal.hit(cfg, 0, 741, 150, 1000, source(1)).stagger);
    assert(normal.stunned(649, false) && !normal.stunned(650, false));
    assert(!normal.hit(cfg, 1000, 741, 200, 1000, source(1)).stagger);
    assert(normal.hit(cfg, 3000, 741, 150, 1000, source(1)).stagger);

    State armored = {};
    Result r = armored.hit(cfg, 0, 710, 150, 1000, source(1));
    assert(!r.stagger && near(r.damage, 75.f));
    assert(!armored.hit(cfg, 1000, 710, 150, 1000, source(1)).stagger);
    assert(armored.hit(cfg, 2000, 710, 150, 1000, source(1)).stagger);
    r = armored.hit(cfg, 2010, 710, 400, 1000, source(1));
    assert(!r.stagger && near(r.damage, 200.f));
    assert(!armored.hit(cfg, 6000, 710, 300, 1000, source(1)).stagger);
    assert(!armored.hit(cfg, 10000, 710, 150, 1000, source(1)).stagger);
    assert(!armored.hit(cfg, 11000, 710, 450, 1000, source(1, .5f)).stagger);

    State giant = {};
    for (uint32_t t = 0; t < 2000; t += 100) {
        r = giant.hit(cfg, t, 700, 100, 1000, source(1));
        assert(!r.stagger && near(r.damage, 5.f));
    }
    assert(!giant.hit(cfg, 2000, 700, 29, 1000, source(2)).stagger);
    assert(!giant.hit(cfg, 2001, 700, 30, 1000, source(3)).stagger);
    r = giant.hit(cfg, 2002, 700, 30, 1000, source(2));
    assert(r.stagger && near(r.damage, 30.f));
    assert(giant.stunned(3501, true) && !giant.stunned(3502, true));
    r = giant.hit(cfg, 4002, 700, 400, 1000, source(2));
    assert(!r.stagger && near(r.damage, 400.f));
    assert(!giant.hit(cfg, 5002, 700, 349, 1000, source(1)).stagger);
    assert(giant.hit(cfg, 5003, 700, 350, 1000, source(1)).stagger);

    State unknown = {};
    assert(!unknown.hit(cfg, 0, 700, 349, 1000, {}).stagger);
    assert(unknown.hit(cfg, 100, 700, 350, 1000, {}).stagger);

    State crowd = {};
    Contacts two = source(1);
    two.add(1, 1.f);
    two.add(2, .5f);
    assert(two.count == 2);
    r = crowd.hit(cfg, 0, 700, 400, 1000, two);
    assert(!r.stagger && near(r.damage, 15.f));
    assert(!crowd.hit(cfg, 4000, 700, 100, 1000, source(3)).stagger);
    assert(!crowd.hit(cfg, 4001, 700, 100, 1000, source(4)).stagger);
    assert(!crowd.hit(cfg, 4002, 700, 0, 1000, source(5)).stagger);
    assert(!crowd.hit(cfg, 4003, 700, 100, 1000, source(5, 0.f)).stagger);
    assert(crowd.hit(cfg, 4004, 700, 100, 1000, source(5)).stagger);

    State wrap = {};
    assert(!wrap.hit(cfg, UINT32_MAX - 1000, 700, 300, 1000, two).stagger);
    assert(wrap.hit(cfg, 0, 700, 100, 1000, source(3)).stagger);
    assert(wrap.stunned(0, true));
    std::puts("Resilience tests passed");
}
