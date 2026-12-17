#pragma once
#include "combat.h"

namespace Combat {
struct Point { float x, y, z; };
inline Point operator+(Point a, Point b) { return {a.x+b.x, a.y+b.y, a.z+b.z}; }
inline Point operator-(Point a, Point b) { return {a.x-b.x, a.y-b.y, a.z-b.z}; }
inline Point operator*(Point a, float k) { return {a.x*k, a.y*k, a.z*k}; }
inline float Dot(Point a, Point b) { return a.x*b.x + a.y*b.y + a.z*b.z; }
inline float Length2(Point a) { return Dot(a,a); }
inline Point Closest(Point a, Point b, Point p) {
    const Point segment = b-a;
    const float len = Length2(segment);
    const float t = len > 1.f ? Dot(p-a, segment)/len : 0.f;
    return a + segment * (t < 0.f ? 0.f : t > 1.f ? 1.f : t);
}

// Move IDs in attacks.inc. Use the initiating move for follow-up clips.
// A grounded foot is never used as evidence of a punch connecting.
inline Move MoveFor(uint32_t id) {
    switch (id) {
    case 3093735620u: case 4274006257u: // ground breaker, ground punch
    case 2617591129u: case 1748100961u: // Colossal stomps
    case 425500: case 2930051035u: case 425300: case 2027543035u:
    case 425100: case 434300: case 464200: case 464210: case 464900:
    case 606940968: case 251334037: case 3159902825u: return Low;
    case 3244639827u: case 2189411062u: case 4208093448u: case 500611066u:
    case 428250: case 454100: case 464600: case 484100: return Body;
    case 487030: case 487040: case 1389601366u: return Grapple;
    default: return Upper;
    }
}
inline bool FootMove(uint32_t id) {
    switch (id) {
    case 502110187: case 3314411512u: case 2617591129u: case 1748100961u:
    case 427200: case 425500: case 2930051035u: case 425300: case 2027543035u:
    case 427210: case 425200: case 425100: case 425000: case 434300:
    case 464200: case 464210: return true;
    default: return false;
    }
}

struct Sweep {
    Point from[2], to[2];
    bool valid[2];
};
struct BodyPoints {
    Point root, forward, crown;
    float height;
    Point tips[4]; // left hand, right hand, left foot, right foot
};
struct Contact {
    Zone zone;
    Point at;
    bool aimed, measured;
};

// The existing range/cone check is the broad phase. In the hit window,
// compare the path of the active pair of limbs to the moving body.
inline Contact Locate(const BodyPoints& b, const Sweep& swing, Point source, Point direction,
                      float reach, Source mode, Move move, int kind, bool colossal) {
    const float h = b.height;
    const Point up = {0.f,1.f,0.f};
    const Point right = {b.forward.z,0.f,-b.forward.x};
    const Point shoulder = b.crown - up * (0.17f*h);
    const Point nape = b.crown - up * (0.09f*h) - b.forward * (0.07f*h);
    const Point centre = b.root + (b.crown-b.root) * 0.63f;
    const Point delta = b.root-source;
    const float lateral = Dot(delta,right);
    const bool left = lateral > 0.f;
    const float along = Dot(delta,direction);
    const float miss = std::fabs(delta.x*direction.z - delta.z*direction.x);
    const bool lined = along > 0.f && miss < 0.17f*h + 70.f;

    if (mode == Shot || mode == Throw) {
        // The game exposes a horizontal heading, not a vertical reticle.
        // Only a centred shot from behind can get nape assistance.
        const bool centred = lined && miss < 0.08f*h + 25.f;
        return {centred ? Head : Torso, centred ? nape : centre, centred,false};
    }
    if (mode == Blast || mode == Area || mode == Volley) {
        if (move == Low) return {left ? LeftLeg : RightLeg, b.root + up*(0.25f*h), false,false};
        return {Torso, centre, false,false};
    }
    const Point anchors[] = {shoulder - right*(0.13f*h), shoulder + right*(0.13f*h),
                             centre - right*(0.07f*h), centre + right*(0.07f*h)};
    const bool low = move == Low;
    const bool close = lined && along < reach*0.88f && std::fabs(delta.y) < h*0.7f + 250.f;
    // Give overhead moves and smaller forms a usable nape attack even when
    // their hand animation passes over or under the target.
    const bool assist = close && move == Upper && (kind >= 2 || colossal);
    const float radius = 100.f + 0.15f*h + (colossal ? 400.f : 0.f);
    float best = radius*radius;
    Contact hit = {Torso, centre, false,false};
    bool found = false;
    for (int i=0; i<2; ++i) if (swing.valid[i]) {
        const Point a = swing.from[i], z = swing.to[i];
        auto candidate = [&](Zone zone, Point p) {
            const float d = Length2(p - Closest(a,z,p));
            if (d < best) { best = d; hit = {zone,p,false,true}; found = true; }
        };
        for (int j=0; j<4; ++j) {
            if (low && j<2) continue;
            const Point p = Closest(anchors[j], b.tips[j], Closest(a,z,b.tips[j]));
            candidate((Zone)j, p);
        }
        if (!low) {
            candidate(Torso, centre);
            candidate(Head, b.crown);
            if (move == Upper && along > 0.f) candidate(Nape, nape);
        }
    }
    if (!found) {
        if (low) return {left ? LeftLeg : RightLeg, (b.tips[left ? 2 : 3]+anchors[left ? 2 : 3])*0.5f, false,false};
        if (move == Upper && std::fabs(lateral) > 0.12f*h)
            hit = {left ? LeftArm : RightArm, anchors[left ? 0 : 1], false,false};
    }
    hit.aimed = assist && (hit.zone == Torso || hit.zone == Head);
    return hit;
}
} // namespace Combat
