#pragma once
#include <cstdint>
#include <cmath>

// Portable decisions for transferring control. Measurements are centimetres
// and real milliseconds. The combat clock stops during a transformation.
namespace Transfer {
struct Actor {
    uint8_t* ch;
    void* pool;
    uint32_t world;
    uint16_t type, index;

    bool same(const Actor& b) const {
        return ch && pool && ch == b.ch && pool == b.pool && world == b.world &&
            type == b.type && index == b.index;
    }
};

// A pool address can be reused before the next character update. Never carry
// a deferred death, cleanup, or credit from one area into the next.
struct Job {
    Actor who;
    uint32_t when;
    uint8_t *controller, *record;
    Actor scout;
};
template<unsigned N> struct Pending {
    Job slots[N] = {};
    unsigned count = 0;
    void discard(unsigned i) {
        slots[i] = slots[--count];
    }
    void prune(uint32_t world, uint32_t now, uint32_t ttl) {
        for (unsigned i = count; i-- > 0; )
            if (slots[i].who.world != world || now - slots[i].when > ttl) discard(i);
    }
    bool add(const Job& item, uint32_t ttl) {
        if (!item.who.ch || !item.who.pool) return false;
        prune(item.who.world,item.when,ttl);
        for (unsigned i = 0; i < count; ++i)
            if (slots[i].who.same(item.who)) return false;
        if (count == N) return false;
        slots[count++] = item;
        return true;
    }
    bool take(const Actor& current, uint32_t now, uint32_t ttl, Job& out) {
        prune(current.world,now,ttl);
        for (unsigned i = count; i-- > 0; ) {
            if (slots[i].who.ch != current.ch) continue;
            const Job item = slots[i];
            discard(i);
            if (item.who.same(current)) { out = item; return true; }
        }
        return false;
    }
};

inline bool boundary(int mode) {
    return (mode >= 0 && mode <= 3) || mode == 5 || mode == 12 || mode == 27 || mode == 28;
}
inline bool playable(int mode, bool battle) {
    return battle && !boundary(mode) && mode != 14;
}

struct Sample {
    Actor id;
    uint8_t* controller;
    uint16_t controllerType;
    uint32_t at;
    float pos[3], face[3];
    bool moving;
    bool fresh(uint32_t now, uint32_t world) const {
        return id.ch && id.pool && controller && id.world == world && now - at <= 350;
    }
};

inline bool inMotion(const Sample& a, const Sample& b) {
    const uint32_t ms = b.at - a.at;
    if (!a.id.same(b.id) || ms > 250) return false;
    if (!ms) return a.moving;
    const float x = b.pos[0]-a.pos[0], y = b.pos[1]-a.pos[1], z = b.pos[2]-a.pos[2];
    // Above a jog, or changing height faster than walking over a small step.
    return x*x+z*z > 0.36f*ms*ms || std::fabs(y) > 0.16f*ms;
}

struct Placement {
    float x, y, z, fx, fz;
    bool airborne;
};
inline bool place(const Sample& scout, float groundDistance, Placement& out) {
    // A vertical ray starts 60 cm above the Scout. Reject missing ground,
    // deep drops and invalid coordinates instead of launching a blind spawn.
    if (!(groundDistance >= 0.f && groundDistance <= 6060.f)) return false;
    for (float v : scout.pos) if (!(std::fabs(v) < 1.e8f)) return false;
    float x = scout.face[0], z = scout.face[2];
    float len = std::sqrt(x*x+z*z);
    if (!(len >= 0.1f && len <= 4.f)) { x = 0.f; z = 1.f; len = 1.f; }
    x /= len; z /= len;
    const bool air = groundDistance >= 130.f;
    const float gap = air || scout.moving ? 0.f : 100.f;
    const float floor = air ? scout.pos[1] + 60.f - groundDistance : scout.pos[1];
    out = {scout.pos[0] + gap*x, floor + 300.f, scout.pos[2] + gap*z, x, z, air};
    return true;
}

inline bool closeEnough(const Sample& a, const Sample& b) {
    const float dx = a.pos[0]-b.pos[0], dz = a.pos[2]-b.pos[2];
    return dx*dx+dz*dz <= 2000.f*2000.f && std::fabs(a.pos[1]-b.pos[1]) <= 6500.f;
}

inline bool controlled(int frames, int scoutTeam, int formTeam, bool pin, bool pinned, uint32_t age) {
    // Two live input frames, both team changes, and one successful position
    // check. Merely hiding the Scout or recording an input fault is insufficient.
    return frames >= 2 && age < 250 && scoutTeam >= 0 && formTeam >= 0 && (!pin || pinned);
}

struct StablePlay {
    uint32_t since = 0, last = 0;
    bool running = false;
    bool frame(uint32_t now, bool active) {
        if (!active || !running || now - last > 500u) since = now;
        last = now;
        running = active;
        return active && now - since >= 4000u;
    }
};
} // namespace Transfer
