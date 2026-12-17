// Build standalone with a C++14 compiler. No game or platform headers required.
#include "../src/combat.h"
#include <cassert>
#include <cstdio>
#include <initializer_list>
#include <limits>

using namespace Combat;

static Impact hit(uint32_t id, uint32_t now, Zone part, Source source = Melee) {
    return { id, now, source, Upper, part, 2, true, false, false, 1.f, false };
}

static void classify() {
    Rules r;
    const float missing = std::numeric_limits<float>::quiet_NaN();
    assert(Height(1500, 200) == 1500);  // a valid size takes priority over posture
    assert(Height(2200, 275) == 300 && Height(0, 640) == 700);
    assert(Height(missing, 1375) == 1500 && Height(11000, 900) == 1000);
    assert(Height(2200, missing) == 2200 && Height(0, 0) == 2200);
    assert(!NeedsOpening(1499, false, false, r));
    assert(NeedsOpening(1500, false, false, r));
    assert(NeedsOpening(300, true, false, r));
    for (int cm : {300, 700}) {
        // Small abnormals only require stagger when their defense demands it.
        for (bool special : {false, true}) {
            State s;
            Impact h = hit(1, 10, Nape);
            h.tough = NeedsOpening((float)cm, false, special, r);
            assert(Resolve(s, h, r).finish == !special);
        }
    }
    r.tallCm = 1800;
    assert(!NeedsOpening(1500, false, false, r) && NeedsOpening(1800, false, false, r));

    assert(Rear(0, 1, 0, 300) == 1 && Rear(0, 1, 0, -300) == -1);
    assert(Rear(-1, 0, 0, 300) == 0);
    assert(std::fabs(Rear(.6f, .8f, 60, 80) - 1.f) < .0001f);
    assert(Rear(0, 0, 1, 10) == -1 && Rear(1, 0, 0, 0) == -1);
    assert(Rear(missing, 1, 2, 0) == -1);
}

static void finishers() {
    Rules r;
    for (Source src : {Melee, Shot, Throw, Area, Volley, Blast}) {
        const bool directed = src == Melee || src == Shot || src == Throw;
        for (Move move : {Upper, Low, Body, Grapple}) {
            for (float rear : {-1.f, 0.f, .4999f, .5f, 1.f}) {
                State s;
                Impact h = hit(1, 0, Nape, src);
                h.tough = false;
                h.move = move;
                h.rear = rear;
                Result a = Resolve(s, h, r);
                assert(a.accepted);
                assert(a.finish == (directed && move == Upper && rear >= .5f));
                assert(a.zone == (a.finish ? Nape : Head));
            }
        }
    }
    // An aimed upper-back hit can compensate for imperfect contact.
    for (Zone contact : {Torso, Head, LeftLeg, RightLeg, LeftArm, RightArm}) {
        State s;
        Impact h = hit(1, 0, contact);
        h.tough = false;
        assert(!Resolve(s, h, r).finish);
        h.aimed = true;
        h.id++;
        assert(Resolve(s, h, r).finish == (contact == Torso || contact == Head));
    }
}

static void parts() {
    Rules r;
    r.stagger = 1000;  // isolate each break from ordinary stagger
    State s;
    uint32_t id = 0, now = 0;
    for (Zone part : {LeftArm, RightArm, Torso, LeftLeg, RightLeg, Head}) {
        Impact h = hit(++id, now, part);
        assert(!Resolve(s, h, r).broken && s.damage[part] == 55);
        h.id = ++id;
        Result second = Resolve(s, h, r);
        assert(second.broken == (part != Torso) && s.damage[part] == r.durability);
        assert(second.opened == (part == LeftLeg || part == RightLeg || part == Head));
        if (part == LeftArm) assert(std::fabs(s.power(r) - .7f) < .0001f);
        if (part == RightArm) assert(std::fabs(s.power(r) - .4f) < .0001f);
        if (part == LeftLeg) assert(s.legs(r) == 1);
        if (part == RightLeg) assert(s.legs(r) == 2);
        h.id = ++id;
        assert(!Resolve(s, h, r).broken && s.damage[part] == r.durability);
        now += r.openingMs;
    }
}

static void stagger() {
    Rules r;
    State s;
    assert(!Resolve(s, hit(1, 0, Nape), r).finish);
    Impact h = hit(2, 1, Nape);
    Result a = Resolve(s, h, r);
    assert(a.opened && !a.finish && s.remaining(1, r) == 4000);
    // One long swing cannot open and finish. A frontal follow-up cannot extend exposure.
    h.now++;
    assert(!Resolve(s, h, r).accepted);
    h.id++;
    h.rear = -1;
    assert(!Resolve(s, h, r).finish && s.remaining(2, r) == 3999);
    State late = s;
    assert(Resolve(s, hit(4, 4000, Nape), r).finish);
    assert(!Resolve(late, hit(4, 4001, Nape), r).finish);
    assert(!late.open && late.pressure == 55);
    // Even with the head already broken, pressure can open a second chance.
    assert(Resolve(late, hit(5, 4002, Head), r).opened);
    assert(Resolve(late, hit(6, 4003, Nape, Throw), r).finish);

    State timeout;
    Impact light = hit(1, 100, LeftArm);
    light.kind = 1;
    assert(Resolve(timeout, light, r).points == 34);
    assert(!Resolve(timeout, hit(2, 8101, Torso), r).opened && timeout.pressure == 55);
    Impact special = hit(3, 16101, RightArm);
    special.kind = 3;
    assert(Resolve(timeout, special, r).points == 65 && timeout.open);

    State wrap;
    r.openingMs = 100;
    Impact grapple = hit(1, UINT32_MAX - 49, Torso);
    grapple.move = Grapple;
    assert(Resolve(wrap, grapple, r).opened);
    assert(wrap.remaining(0, r) == 50 && wrap.remaining(50, r) == 0);
}

static void competingImpacts() {
    State s, other;
    Rules r;
    assert(!Resolve(s, hit(0, 0, Torso), r).accepted);
    Impact swing = hit(1, 1, Torso);
    Impact stone = hit(1, 2, RightArm, Volley);
    Impact blast = hit(1, 3, LeftLeg, Blast);
    blast.colossal = true;
    assert(Resolve(s, swing, r).accepted && Resolve(other, swing, r).accepted);
    assert(Resolve(s, stone, r).points == 38);
    Result b = Resolve(s, blast, r);
    assert(b.points == 100 && b.opened && !b.finish);
    for (Impact repeat : {swing, stone, blast}) {
        repeat.now = 4;
        repeat.contact = Nape;
        assert(!Resolve(s, repeat, r).accepted);
    }
    assert(s.last == 3 && s.damage[Head] == 0);
    Impact area = hit(2, 5, Nape, Area);
    area.colossal = true;
    assert(Resolve(s, area, r).points == 76);
    assert(Resolve(s, hit(3, 6, Nape, Shot), r).finish);
}

static void boss() {
    State s;
    Rules r;
    Impact h = hit(1, 0, Nape);
    h.boss = true;
    h.tough = false; // boss status alone requires exposure
    State fresh;
    Result guarded = Resolve(fresh, h, r);
    assert(!guarded.finish && !guarded.phase && guarded.points == 36);
    for (int stage = 1; stage <= r.bossOpenings; ++stage) {
        for (int i = 0; i < 2; ++i) {
            h.id++;
            h.source = Blast;
            Result b = Resolve(s, h, r);
            assert(!b.finish && !b.phase && b.points == 66 && b.opened == (i == 1));
        }
        h.id++;
        h.source = Melee;
        Result a = Resolve(s, h, r);
        if (stage == r.bossOpenings) assert(a.finish && !a.phase);
        else assert(a.phase && !a.finish && !s.open && !s.pressure && s.phases == stage);
    }
}

int main() {
    classify();
    finishers();
    parts();
    stagger();
    competingImpacts();
    boss();
    std::puts("PASS: heights, rear contact, body parts, stagger, overlapping impacts and bosses");
}
