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
    case 425100: case 434300: case 464900: return Down;
    case 425500: case 2930051035u: case 425300: case 2027543035u:
    case 464200: case 464210:
    case 606940968: case 251334037: case 3159902825u: return Low;
    case 3244639827u: case 2189411062u: case 4208093448u: case 500611066u:
    case 428250: case 454100: case 464600: case 484100:
    // Also deny a neck finish when a ranged or steam move plays an
    // unlisted follow-up clip which falls back to the generic sweep.
    case 2126107256u: case 619850122u: case 1750828862u:
    case 434700: case 434800: case 434900: case 435000: case 435050:
    case 435100: case 1949584973u: case 435300:
    case 465100: case 521465829u: case 1975930271u: case 2778937641u: case 2698435466u:
    case 1999431830u: case 3790606497u: case 951883014u: case 2612063944u:
    case 3469983776u: return Body;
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
inline bool BiteMove(uint32_t id) {
    switch (id) {
    case 454300: case 484300: // leaping bite
    case 484600: case 484605: // crushing bite
    case 464500: return true; // Cart bite
    default: return false;
    }
}

struct LimbFrame {
    Point root, tip[2];
    bool valid[2];
    float time; // animation time in seconds
};
struct Sweep {
    Point from[2], to[2];
    bool valid[2];
    bool inWindow;
};
// Sample during wind-up and recovery, but count only the portion traversed
// within the hit window. A frame may cross either boundary or both.
inline Sweep ClipSwing(const LimbFrame& a, const LimbFrame& b, float start, float end) {
    Sweep s = {};
    const float dt = b.time-a.time;
    const bool continuous = dt > 0.f && dt <= 0.30f;
    s.inWindow = b.time >= start && (b.time <= end || (continuous && a.time < end));
    if (!continuous || !s.inWindow || !(end > start)) return s;
    const float lo = a.time < start ? (start-a.time)/dt : 0.f;
    const float hi = b.time > end ? (end-a.time)/dt : 1.f;
    const Point travel = b.root-a.root;
    for (int i=0; i<2; ++i) if (a.valid[i] && b.valid[i]) {
        const Point motion = b.tip[i]-a.tip[i];
        // A resting hand carried forward by a lunge is not a punch. Ignore
        // pose jitter below one metre per second of animation time.
        if (!(Length2(motion-travel) > 100.f*100.f*dt*dt)) continue;
        s.from[i] = a.tip[i] + motion*lo;
        s.to[i] = a.tip[i] + motion*hi;
        s.valid[i] = Length2(s.to[i]-s.from[i]) > 1.f;
    }
    return s;
}
struct BodyPoints {
    Point root, forward, crown;
    float height;
    Point tips[4]; // left hand, right hand, left foot, right foot
    bool headValid; // the fallback standing pose is only for ordinary damage
};
struct Contact {
    Zone zone;
    Point at;
    bool nape, measured;
    float neckMiss; // shortest sampled distance to the nape, cm, or -1 if unobserved
};

// The existing range/cone check is the broad phase. In the hit window,
// compare the path of the active pair of limbs to the moving body.
inline Contact Locate(const BodyPoints& b, const Sweep& swing, Point source, Point direction,
                      float reach, Source mode, Move move, int /*kind*/, bool colossal) {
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

    if (mode == Shot || mode == Throw) {
        // A horizontal heading alone cannot establish contact with the neck.
        const bool centred = along > 0.f && miss < 0.08f*h + 25.f;
        return {centred ? Head : Torso, centred ? b.crown : centre, false,false,-1.f};
    }
    if (mode == Blast || mode == Area || mode == Volley) {
        if (move == Low || move == Down) return {left ? LeftLeg : RightLeg, b.root + up*(0.25f*h), false,false,-1.f};
        return {Torso, centre, false,false,-1.f};
    }
    const Point anchors[] = {shoulder - right*(0.13f*h), shoulder + right*(0.13f*h),
                             centre - right*(0.07f*h), centre + right*(0.07f*h)};
    const bool low = move == Low || move == Down;
    // The nape has its own small volume, entirely behind the head, even
    // against a Colossal fist. A crossed neck beats a nearer body point.
    const bool checkNeck = mode == Melee && PrecisionMove(move) && b.headValid &&
                           Length2(b.forward) > 0.9f && along > 0.f && along <= reach;
    const float neckRadius = h < 2440.f ? 3.f + 0.05f*h : 125.f;
    const float radius = 60.f + (h < 2000.f ? 0.09f*h : 180.f) + (colossal ? 100.f : 0.f);
    float best = radius*radius;
    float neck2 = -1.f;
    Contact hit = {Torso, centre, false,false,-1.f};
    bool found = false;
    for (int i=0; i<2; ++i) if (swing.inWindow && swing.valid[i]) {
        const Point a = swing.from[i], z = swing.to[i];
        if (!(Length2(z-a) > 1.f)) continue;
        // A descending fist or foot can reach the neck of a short Titan.
        // Its windup, a horizontal sweep or the surrounding shock cannot.
        const float drop = a.y-z.y;
        if (checkNeck && (move != Down || (drop > 1.f && drop*drop >= 0.25f*Length2(z-a)))) {
            const float d = Length2(nape - Closest(a,z,nape));
            if (neck2 < 0.f || d < neck2) neck2 = d;
        }
        auto candidate = [&](Zone zone, Point p) {
            const float d = Length2(p - Closest(a,z,p));
            if (d < best) { best = d; hit = {zone,p,false,true,-1.f}; found = true; }
        };
        for (int j=0; j<4; ++j) {
            if (low && j<2) continue;
            const Point p = Closest(anchors[j], b.tips[j], Closest(a,z,b.tips[j]));
            candidate((Zone)j, p);
        }
        if (!low) {
            candidate(Torso, centre);
            candidate(Head, b.crown);
        }
    }
    if (neck2 >= 0.f && neck2 <= neckRadius*neckRadius)
        return {Nape, nape, true,true,std::sqrt(neck2)};
    if (!found) {
        if (low) return {left ? LeftLeg : RightLeg, (b.tips[left ? 2 : 3]+anchors[left ? 2 : 3])*0.5f, false,false,-1.f};
        if (move == Upper && std::fabs(lateral) > 0.12f*h)
            hit = {left ? LeftArm : RightArm, anchors[left ? 0 : 1], false,false,-1.f};
    }
    if (neck2 >= 0.f) hit.neckMiss = std::sqrt(neck2);
    return hit;
}
} // namespace Combat
