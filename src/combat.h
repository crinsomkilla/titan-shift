#pragma once
// Pure combat rules. No game pointers or wall clock. Coordinates are in centimetres.
#include <cstdint>
#include <cmath>

namespace Combat {
enum Zone { LeftArm, RightArm, LeftLeg, RightLeg, Head, Torso, Nape };
enum Source { Melee, Shot, Area, Volley, Throw, Blast };
enum Move { Upper, Low, Body, Grapple, Down };
inline bool PrecisionMove(Move move) { return move == Upper || move == Down; }
struct Rules {
    int durability = 100;
    int stagger = 100;
    unsigned openingMs = 4000;
    int bossOpenings = 2;
    float rearCos = 0.5f;
    int tallCm = 1500;
};

struct State {
    int damage[Nape] = {};
    int pressure = 0, phases = 0;
    uint32_t opened = 0, last = 0;
    bool open = false;
    uint32_t openedBy = 0, followThrough = 0;
    // A continuing swing, a projectile in flight and the expanding blast can overlap.
    uint32_t lastSwing = 0, lastBlast = 0, lastShot = 0;
    bool seen(Source source, uint32_t id) const {
        if (source == Blast) return lastBlast == id;
        if (source == Throw || source == Volley) return lastShot == id;
        return lastSwing == id;
    }
    unsigned remaining(uint32_t now, const Rules& r) const {
        const unsigned elapsed = now - opened;
        return open && elapsed < r.openingMs ? r.openingMs - elapsed : 0;
    }
    int legs(const Rules& r) const {
        return (damage[LeftLeg] >= r.durability) + (damage[RightLeg] >= r.durability);
    }
    float power(const Rules& r) const {
        const int arms = (damage[LeftArm] >= r.durability) + (damage[RightArm] >= r.durability);
        return 1.f - arms * 0.30f;
    }
};

struct Impact {
    uint32_t id, now;
    Source source;
    Move move;
    Zone contact;
    int kind; // attack table 1 light, 2 heavy, 3 special
    bool tough, boss;
    float rear; // cosine with the target's back, -1 for invalid facing
    bool neckContact; // measured moving strike, valid head sample, real hit window
    int form = 741; // base move set, including variants
    uint32_t action = 0, moveId = 0;
    bool berserk = false;
};
struct Result {
    bool accepted = false, finish = false, phase = false, opened = false, broken = false;
    Zone zone = Torso;
    int points = 0;
};

// Use measured head height only for missing or placeholder values. A crouch must
// not demote a previously identified tall enemy. Reported sizes use cm.
inline float Height(float reported, float headAboveGround) {
    if (reported >= 200.f && reported <= 10000.f && reported != 2200.f) return reported;
    if (headAboveGround >= 150.f && headAboveGround <= 9500.f) {
        const float estimate = headAboveGround * 1.09f;
        return std::floor((estimate + 25.f) / 50.f) * 50.f;
    }
    return 2200.f;
}

inline float Rear(float fx, float fz, float dx, float dz) {
    // dx,dz point from the source towards the target.
    const float a = fx*fx + fz*fz, b = dx*dx + dz*dz;
    if (!(a > 0.09f && a < 4.f && b > 1.f)) return -1.f;
    return (fx*dx + fz*dz) / std::sqrt(a*b);
}

inline bool NeedsOpening(float height, bool boss, bool special, const Rules& r) {
    return boss || special || height >= r.tallCm;
}

// Impact points drive both part damage and the capped native body hit. Balance
// damage and stagger separately: an armored charge is better at making an
// opening than a claw attack, even when the claw hits a vulnerable limb.
struct Strike {
    int damage, stagger;
};
inline Strike Strength(const Impact& h) {
    const bool light = h.kind == 1, heavy = h.kind == 2;
    const bool limb = h.contact >= LeftArm && h.contact <= RightLeg;
    int damage = light ? 34 : heavy ? 55 : 65;
    int pressure = 0;
    switch (h.form) {
    case 741: // Attack
        if (h.moveId == 906540452u) damage = 84; // hardened fist
        if (h.berserk) damage = damage * 5 / 4;
        break;
    case 710: // Armored
        damage = light ? 42 : heavy ? 67 : 82;
        if (h.move == Body || h.moveId == 894983249u) pressure = 44;
        break;
    case 720: // Female
        damage = light ? 29 : heavy ? 51 : 62;
        if (h.move == Low || h.move == Down) { damage += 21; pressure = 32; }
        if (h.moveId == 427200u || h.moveId == 427210u) damage += 14;
        break;
    case 730: // Beast
        damage = light ? 32 : heavy ? 59 : 70;
        if (h.source == Throw) damage = 86;
        if (h.moveId == 434700u) damage = 106;
        if (h.moveId == 434600u) damage = 92;
        break;
    case 750: // Ymir
        damage = light ? 25 : heavy ? 43 : 60;
        if (limb) damage += 19;
        if (h.moveId == 454300u) damage += 36;
        break;
    case 790: // Jaw
        damage = light ? 27 : heavy ? 47 : 71;
        if (limb) damage += 25;
        if (h.moveId == 484300u || h.moveId == 484600u || h.moveId == 484605u) damage += 38;
        break;
    case 760: // Cart
        damage = light ? 19 : heavy ? 35 : 46;
        if (h.source == Shot) damage = h.moveId == 465100u ? 45 : 69;
        if (h.moveId == 464500u) damage = 51;
        break;
    case 780: // War Hammer
        damage = light ? 46 : heavy ? 78 : 96;
        if (h.source == Shot) damage = light ? 38 : 81;
        if (h.moveId == 1368696913u) { damage = 112; pressure = 22; }
        break;
    case 700: // Colossal
        damage = light ? 114 : heavy ? 156 : 174;
        break;
    }
    if (h.source == Area) {
        damage = h.form == 700 ? 88 : h.form == 780 ? 62 : h.form == 730 ? 27 : 38;
        pressure = h.form == 730 ? 49 : 0;
    }
    if (h.source == Volley) damage = h.form == 730 ? 54 : 38;
    if (h.source == Blast) damage = 100;
    if (h.move == Grapple) pressure += damage;
    if (h.boss) { damage = damage * 2 / 3; pressure = pressure * 2 / 3; }
    return {damage, damage + pressure};
}

inline Result Resolve(State& s, const Impact& h, const Rules& r) {
    Result out;
    if (!h.id || (unsigned)h.contact > Nape) return out;
    const bool exposed = s.remaining(h.now, r) > 0;
    const bool vulnerable = !(h.tough || h.boss) ||
        (exposed && (!h.action || h.action != s.openedBy));
    const bool finish = h.source == Melee && PrecisionMove(h.move) && h.neckContact &&
        h.contact == Nape && h.rear >= r.rearCos && vulnerable;
    // The striking limb may brush a shoulder before it reaches the nape. Permit
    // only that final contact to supersede a graze. No second body hit, no
    // opportunity created and spent by one animation (including follow-ups).
    const bool repeat = s.seen(h.source, h.id);
    if (repeat && !(finish && s.followThrough == h.id)) return out;
    if (h.source == Blast) s.lastBlast = h.id;
    else if (h.source == Throw || h.source == Volley) s.lastShot = h.id;
    else {
        s.lastSwing = h.id;
        s.followThrough = !finish && vulnerable && h.source == Melee && PrecisionMove(h.move) ? h.id : 0;
    }
    out.accepted = true;
    if (h.now - s.last > 8000u) s.pressure = 0;
    s.last = h.now;
    s.open = exposed;
    const Strike strike = Strength(h);
    out.points = strike.damage;
    if (finish) {
        out.zone = Nape;
        s.open = false;
        s.pressure = 0;
        if (h.boss && s.phases + 1 < r.bossOpenings) {
            ++s.phases;
            out.phase = true;
        } else out.finish = true;
        return out;
    }
    out.zone = h.contact == Nape ? Head : h.contact;
    int& part = s.damage[out.zone];
    const int before = part;
    part = part + strike.damage < r.durability ? part + strike.damage : r.durability;
    out.broken = out.zone != Torso && before < r.durability && part == r.durability;
    // A broken part can still contribute stagger after an opening expires.
    if (!exposed) {
        s.pressure += strike.stagger;
        if (s.pressure >= r.stagger || (out.broken && (out.zone == LeftLeg ||
            out.zone == RightLeg || out.zone == Head))) {
            s.open = out.opened = true;
            s.opened = h.now;
            s.openedBy = h.action;
            s.pressure = 0;
        }
    }
    return out;
}
} // namespace Combat
