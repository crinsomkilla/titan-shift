#pragma once
// Pure combat rules. No game pointers or wall clock. Coordinates are in centimetres.
#include <cstdint>
#include <cmath>

namespace Combat {
enum Zone { LeftArm, RightArm, LeftLeg, RightLeg, Head, Torso, Nape };
enum Source { Melee, Shot, Area, Volley, Throw, Blast };
enum Move { Upper, Low, Body, Grapple };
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
    bool tough, boss, colossal;
    float rear; // cosine with the target's back, -1 for invalid facing
    bool aimed; // high, lined-up strike at close range or a precise directional shot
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

inline Result Resolve(State& s, const Impact& h, const Rules& r) {
    Result out;
    if (!h.id || s.seen(h.source, h.id)) return out;
    if (h.source == Blast) s.lastBlast = h.id;
    else if (h.source == Throw || h.source == Volley) s.lastShot = h.id;
    else s.lastSwing = h.id;
    out.accepted = true;
    if (h.now - s.last > 8000u) s.pressure = 0;
    s.last = h.now;
    const bool exposed = s.remaining(h.now, r) > 0;
    s.open = exposed;
    const bool directed = h.source == Melee || h.source == Shot || h.source == Throw;
    const bool high = h.move == Upper && (h.contact == Torso || h.contact == Head || h.contact == Nape);
    // Evaluate before accumulating stagger. The blow opening a tough target
    // can never also be the finisher, including on a prolonged hit window.
    if (directed && high && h.rear >= r.rearCos && (h.contact == Nape || h.aimed)
            && (exposed || !(h.tough || h.boss))) {
        out.zone = Nape;
        if (h.boss && s.phases + 1 < r.bossOpenings) {
            ++s.phases;
            s.open = false;
            s.pressure = 0;
            out.phase = true;
            out.points = r.stagger;
        } else out.finish = true;
        return out;
    }
    const unsigned index = (unsigned)h.contact < Nape ? (unsigned)h.contact : (unsigned)Head;
    out.zone = (Zone)index;
    int power = h.kind == 1 ? 34 : h.kind == 2 ? 55 : 65;
    if (h.source == Area || h.source == Volley) power = 38;
    if (h.colossal) power *= 2;
    if (h.source == Blast) power = 100;
    if (h.boss) power = power * 2 / 3;
    int& part = s.damage[index];
    const int before = part;
    part = part + power < r.durability ? part + power : r.durability;
    out.broken = out.zone != Torso && before < r.durability && part == r.durability;
    // Energy past the part's limit still destabilizes the body, so no
    // enemy can be left permanently unfinishable after a missed opening.
    out.points = power;
    if (!exposed) {
        s.pressure += h.move == Grapple ? power * 2 : power;
        if (s.pressure >= r.stagger || (out.broken && (out.zone == LeftLeg ||
            out.zone == RightLeg || out.zone == Head))) {
            s.open = out.opened = true;
            s.opened = h.now;
            s.pressure = 0;
        }
    }
    return out;
}
} // namespace Combat
