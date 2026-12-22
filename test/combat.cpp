// Build standalone with a C++14 compiler. No game or platform headers required.
#include "../src/combat.h"
#include <cassert>
#include <cstdio>
#include <initializer_list>
#include <limits>

using namespace Combat;

static Impact hit(uint32_t id, uint32_t now, Zone part, Source source = Melee) {
    return { id, now, source, Upper, part, 2, true, false, 1.f, part == Nape };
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
        const bool directed = src == Melee;
        for (Move move : {Upper, Low, Body, Grapple, Down}) {
            for (float rear : {-1.f, 0.f, .4999f, .5f, 1.f}) {
                State s;
                Impact h = hit(1, 0, Nape, src);
                h.tough = false;
                h.move = move;
                h.rear = rear;
                Result a = Resolve(s, h, r);
                assert(a.accepted);
                assert(a.finish == (directed && (move == Upper || move == Down) && rear >= .5f));
                assert(a.zone == (a.finish ? Nape : Head));
            }
        }
    }
    // Even a point-blank, rear, heavy strike into an open head/torso
    // cannot finish, including if the other contact flag was set in error.
    for (Zone contact : {Torso, Head, LeftLeg, RightLeg, LeftArm, RightArm, Nape}) {
        for (bool tough : {false, true}) for (bool measured : {false, true}) {
            State s;
            s.open = true;
            Impact h = hit(1, 0, contact);
            h.tough = tough;
            h.neckContact = measured;
            assert(Resolve(s,h,r).finish == (contact == Nape && measured));
        }
    }
}

static void followThrough() {
    Rules r;
    State s;
    Impact h = hit(1, 0, Torso);
    h.action = 77;
    h.form = 700;
    assert(Resolve(s,h,r).opened);
    h.contact = Nape;
    h.neckContact = true;
    assert(!Resolve(s,h,r).accepted); // late frame of the same blow
    h.id++;
    assert(!Resolve(s,h,r).finish); // next animation in the same button press
    h.action++;
    h.id++;
    h.contact = LeftArm;
    h.neckContact = false;
    assert(Resolve(s,h,r).accepted);
    assert(!Resolve(s,h,r).accepted);
    h.contact = Nape;
    h.neckContact = true;
    State expired = s;
    assert(Resolve(s,h,r).finish); // an exposed neck after brushing an arm
    assert(!Resolve(s,h,r).accepted);
    h.now = r.openingMs;
    assert(!Resolve(expired,h,r).accepted); // cannot spend an expired opening
}

static void forms() {
    Rules r;
    Impact h = hit(1, 0, Torso);
    for (int form : {700,710,720,730,741,750,760,780,790}) {
        h.form = form;
        h.kind = 1;
        int light = Strength(h).damage;
        h.kind = 2;
        int heavy = Strength(h).damage;
        h.kind = 3;
        assert(light < heavy && heavy < Strength(h).damage);
        for (int other : {700,710,720,730,741,750,760,780,790}) {
            if (other == form) continue;
            Impact k = h;
            k.form = other;
            k.kind = 2;
            assert(Strength(k).damage != heavy);
        }
        State s;
        for (unsigned i = 1; i <= 50; ++i) {
            Impact body = h;
            body.id = body.action = i;
            body.now = 25*i;
            Result a = Resolve(s,body,r);
            assert(a.accepted && !a.finish && !a.phase && a.points == Strength(body).damage);
        }
        assert(s.open);
    }
    h.form = 710;
    h.move = Body;
    State s;
    assert(Resolve(s,h,r).opened);
    h.form = 720;
    h.kind = 2;
    h.move = Low;
    assert(Strength(h).stagger >= r.stagger && Strength(h).damage == 72);
    h.move = Upper;
    h.form = 790;
    h.moveId = 484300;
    assert(Strength(h).damage == 85);
    h.contact = RightLeg;
    assert(Strength(h).damage == 110);
    h.form = 730;
    h.source = Throw;
    h.moveId = 434700;
    assert(Strength(h).damage == 106);
    h.source = Volley;
    assert(Strength(h).damage == 54);
    h.form = 741;
    h.source = Melee;
    h.moveId = 906540452u;
    assert(Strength(h).damage == 84);
    h.berserk = true;
    assert(Strength(h).damage == 105);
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
    assert(!Resolve(late, hit(6, 4003, Nape, Throw), r).finish);
    assert(Resolve(late, hit(7, 4004, Nape), r).finish);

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
    blast.form = 700;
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
    area.form = 700;
    assert(Resolve(s, area, r).points == 88);
    assert(!Resolve(s, hit(3, 6, Nape, Shot), r).finish);
    assert(Resolve(s, hit(4, 7, Nape), r).finish);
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
    followThrough();
    forms();
    parts();
    stagger();
    competingImpacts();
    boss();
    std::puts("PASS: strict nape, all nine move sets, follow-through, height, limbs, stagger, overlaps and bosses");
}
