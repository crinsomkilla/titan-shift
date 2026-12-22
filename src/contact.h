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
inline float Unit(float x) { return x < 0.f ? 0.f : x > 1.f ? 1.f : x; }
// Closest points of two finite segments, including interior crossings.
// Alternately projecting one endpoint onto the other segment misses
// oblique strikes that pass between the shoulder and hand in one frame.
inline float SegmentGap2(Point a, Point z, Point p, Point q, Point& onBody) {
    const Point u = z-a, v = q-p, r = a-p;
    const float aa = Dot(u,u), bb = Dot(u,v), cc = Dot(v,v);
    const float d = Dot(u,r), e = Dot(v,r);
    float s = 0.f, t = 0.f;
    if (cc < 0.0001f) {
        if (aa >= 0.0001f) s = Unit(-d/aa);
    } else if (aa < 0.0001f) t = Unit(e/cc);
    else {
        const double det = (double)aa*cc - (double)bb*bb;
        if (det > 1.e-7*aa*cc) s = Unit((float)(((double)bb*e - (double)cc*d)/det));
        t = (bb*s + e)/cc;
        if (t < 0.f) { t = 0.f; s = Unit(-d/aa); }
        else if (t > 1.f) { t = 1.f; s = Unit((bb-d)/aa); }
    }
    onBody = p + v*t;
    return Length2(a + u*s - onBody);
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
inline bool RamMove(uint32_t id) {
    switch (id) {
    case 3244639827u: case 2189411062u: case 4208093448u: case 500611066u:
    case 428250: case 454100: case 464600: case 484100: return true;
    default: return false;
    }
}

struct LimbFrame {
    Point root, tip[2];
    bool valid[2];
    float time; // animation time in seconds
};
// The game can store several non-overlapping active spans in one clip.
// Keep those gaps. Use the original timing for open-ended or incomplete
// records, which have no reliable individual end times.
struct Windows {
    struct Span { float start, end; };
    Span span[64] = {};
    unsigned count = 0;
    bool incomplete = false;
    void add(float start, float end) {
        if (!(start >= 0.f && end > start && end-start <= 5.f) || count == 64) {
            incomplete = true;
            return;
        }
        for (unsigned i=0; i<count;) {
            const Span other = span[i];
            if (other.end < start || end < other.start) { ++i; continue; }
            if (other.start < start) start = other.start;
            if (other.end > end) end = other.end;
            span[i] = span[--count];
        }
        span[count++] = {start,end};
    }
    bool select(float from, float to, float& start, float& end) const {
        if (incomplete || count < 2) return true;
        // On a long frame keep the largest active portion. Never join
        // separate windows through a non-damaging part of the animation.
        float best = -1.f;
        Span selected = {};
        for (unsigned i=0; i<count; ++i) {
            const float low = span[i].start > start ? span[i].start : start;
            const float high = span[i].end < end ? span[i].end : end;
            const float length = (high < to ? high : to) - (low > from ? low : from);
            if (high > low && length >= 0.f && length > best) {
                selected = {low,high};
                best = length;
            }
        }
        if (best < 0.f) return false;
        start = selected.start;
        end = selected.end;
        return true;
    }
};
// Only melee needs pre-roll for a previous pose. A single slow frame can
// contain the whole release of a projectile, but a stale sample must not.
inline bool ProbeAt(Source mode, float previous, float now, float start, float end,
                    bool open, bool land) {
    if (!(start >= 0.f && end > start && now >= 0.f)) return false;
    const bool crossed = previous >= 0.f && previous < end && now > end && now-previous <= 0.30f;
    if (mode == Melee) return now >= start-0.20f && (open || now <= end || crossed);
    if (!(now >= start && (now <= end || crossed))) return false;
    if (mode == Area) return now <= end || previous < start;
    return land;
}
struct Sweep {
    Point from[2], to[2];
    bool valid[2];
    bool inWindow;
    bool observed = false;
    uint32_t sequence = 0;
    float lo = 0.f, hi = 1.f;
    float extension = 0.f; // weapon estimate, ordinary contacts only
    bool moving() const { return valid[0] || valid[1]; }
};
// Rank a single close target when the animation provides no limb samples
// at all. A tracked miss, even a stationary limb, is never a range hit.
inline float AssistScore(const Sweep& s, bool land, Point delta, Point direction, float reach) {
    if (!land || !s.inWindow || s.observed || s.moving() || !(reach > 0.f)) return -1.f;
    const float ahead = Dot(delta,direction);
    const float side = std::fabs(delta.x*direction.z-delta.z*direction.x);
    if (!(ahead > 0.f && ahead <= 0.75f*reach && side <= 0.16f*reach &&
          side <= 0.45f*ahead && std::fabs(delta.y) <= 0.32f*reach)) return -1.f;
    return ahead + 2.f*side + std::fabs(delta.y);
}
inline bool FlightPath(Source source, Point delta, Point direction, float reach) {
    const float forward = Dot(delta,direction);
    const float side = std::fabs(delta.x*direction.z - delta.z*direction.x);
    if (!(forward > 0.f && forward <= reach)) return false;
    // Aimed fire keeps a bounded allowance for distant moving targets.
    // Stone volleys deliberately spread out and may strike multiple Titans.
    if (source == Volley) return side <= 700.f + forward*0.35f && std::fabs(delta.y) < 4000.f;
    const float spread = forward < 12000.f ? forward : 12000.f;
    const float width = source == Throw ? 270.f + spread*0.02f : 160.f + spread*0.01f;
    return side <= width && std::fabs(delta.y) < 2400.f;
}
// Sample during wind-up and recovery, but count only the portion traversed
// within the hit window. A frame may cross either boundary or both.
inline Sweep ClipSwing(const LimbFrame& a, const LimbFrame& b, float start, float end,
                       bool carried = false, const Windows* windows = nullptr) {
    Sweep s = {};
    const float dt = b.time-a.time;
    const bool continuous = dt > 0.f && dt <= 0.30f;
    s.observed = a.valid[0] || a.valid[1] || b.valid[0] || b.valid[1];
    if (windows && !windows->select(continuous ? a.time : b.time,b.time,start,end)) return s;
    s.inWindow = end > start && b.time >= start && (b.time <= end || (continuous && a.time < end));
    if (!continuous || !s.inWindow || !(end > start)) return s;
    const float lo = a.time < start ? (start-a.time)/dt : 0.f;
    const float hi = b.time > end ? (end-a.time)/dt : 1.f;
    s.lo = lo;
    s.hi = hi;
    const Point travel = b.root-a.root;
    for (int i=0; i<2; ++i) if (a.valid[i] && b.valid[i]) {
        const Point motion = b.tip[i]-a.tip[i];
        // A resting hand carried forward by a lunge is not a punch. Ignore
        // pose jitter below one metre per second of animation time.
        if (!(Length2(carried ? motion : motion-travel) > 100.f*100.f*dt*dt)) continue;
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

// Compare consecutive frames of the same swing in the target's moving
// frame of reference. Discontinuous samples must never sweep through space.
struct BodyMotion {
    Point body = {}, neck = {};
    bool allowNeck = true;
};
inline BodyMotion Movement(const BodyPoints& old, const BodyPoints& now) {
    const Point travel = now.root-old.root;
    const float limit = 80.f + 0.26f*now.height;
    if (!(Length2(travel) < limit*limit)) return {{},{},false};
    const Point head = now.crown-old.crown - (now.forward-old.forward)*(0.07f*now.height);
    const bool neck = old.headValid && now.headValid && Dot(old.forward,now.forward) > 0.85f &&
                      Length2(head) < limit*limit;
    return {travel,neck ? head : Point{},neck};
}
struct Contact {
    Zone zone;
    Point at;
    bool nape, measured;
    float neckMiss; // shortest sampled distance to the nape, cm, or -1 if unobserved
    bool weapon = false;
};
struct MissTrace {
    float gap = -1.f, neck = -1.f;
    Zone nearest = Torso;
    void candidate(Zone zone, float distance2, float radius) {
        if (!(distance2 >= 0.f && distance2 < 1.e10f)) return;
        const float d = std::sqrt(distance2)-radius;
        if (gap < 0.f || d < gap) { gap = d > 0.f ? d : 0.f; nearest = zone; }
    }
};

inline float WeaponExtension(uint32_t id, int weapon) {
    switch (id) {
    case 1368696913u: case 1165605580u: case 3984061601u: case 1316938091u: return 700.f;
    case 1970462746u: return 450.f;
    case 3112274798u: return weapon == 2 ? 450.f : 0.f;
    default: return 0.f;
    }
}

inline Point WeaponAxis(Point hand, Point root, Point ahead) {
    const Point flat = {hand.x-root.x,0.f,hand.z-root.z};
    const float d2 = Length2(flat);
    if (!(d2 > 50.f*50.f && Dot(flat,ahead) > 0.f)) return {};
    return flat*(1.f/std::sqrt(d2));
}

// The existing range/cone check is the broad phase. In the hit window,
// compare the path of the active pair of limbs to the moving body.
inline Contact Locate(const BodyPoints& b, const Sweep& swing, Point source, Point direction,
                      float reach, Source mode, Move move, int /*kind*/, bool colossal,
                      BodyMotion target = {}, MissTrace* trace = nullptr) {
    const float h = b.height;
    const Point up = {0.f,1.f,0.f};
    const Point right = {b.forward.z,0.f,-b.forward.x};
    const Point shoulder = b.crown - up * (0.17f*h);
    const Point nape = b.crown - up * (0.09f*h) - b.forward * (0.07f*h);
    const Point centre = b.root + (b.crown-b.root) * 0.63f;
    const Point hip = b.root + (b.crown-b.root) * 0.48f;
    const Point delta = b.root-source;
    const float lateral = Dot(delta,right);
    const bool left = lateral > 0.f;
    const float along = Dot(delta,direction);

    if (mode == Shot || mode == Throw) {
        // The game supplies a horizontal heading, with no vertical aim.
        return {Torso, centre, false,false,-1.f};
    }
    if (mode == Blast || mode == Area || mode == Volley) {
        if (move == Low || move == Down) return {left ? LeftLeg : RightLeg, b.root + up*(0.25f*h), false,false,-1.f};
        return {Torso, centre, false,false,-1.f};
    }
    const Point anchors[] = {shoulder - right*(0.13f*h), shoulder + right*(0.13f*h),
                             hip - right*(0.07f*h), hip + right*(0.07f*h)};
    const bool low = move == Low;
    // The nape has its own small volume, entirely behind the head, even
    // against a Colossal fist. A crossed neck beats a nearer body point.
    const bool checkNeck = mode == Melee && PrecisionMove(move) && b.headValid && target.allowNeck &&
                           Length2(b.forward) > 0.9f && along > 0.f && along <= reach;
    const float neckRadius = h < 2440.f ? 3.f + 0.05f*h : 125.f;
    const float size = h < 2000.f ? h : 2000.f;
    const float fist = colossal ? 145.f : 55.f;
    float best = 1.e20f;
    float neck2 = -1.f;
    Contact hit = {Torso, centre, false,false,-1.f};
    bool found = false;
    for (int i=0; i<2; ++i) if (swing.inWindow && swing.valid[i]) {
        const Point first = swing.from[i], last = swing.to[i];
        if (!(Length2(last-first) > 1.f)) continue;
        // A descending fist or foot can reach the neck of a short Titan.
        // Its windup, a horizontal sweep or the surrounding shock cannot.
        const float drop = first.y-last.y;
        if (checkNeck && (move != Down || (drop > 1.f && drop*drop >= 0.25f*Length2(last-first)))) {
            const Point a = first + target.neck*(1.f-swing.lo);
            const Point z = last + target.neck*(1.f-swing.hi);
            const float d = Length2(nape - Closest(a,z,nape));
            if (neck2 < 0.f || d < neck2) neck2 = d;
            if (trace && (trace->neck < 0.f || d < trace->neck*trace->neck)) trace->neck = std::sqrt(d);
        }
        const Point a = first + target.body*(1.f-swing.lo);
        const Point z = last + target.body*(1.f-swing.hi);
        // Only estimate the weapon out from a moving, forward-reaching
        // hand. A real hand contact always outranks this approximation.
        const Point axisA = swing.extension > 0.f ? WeaponAxis(first,source,direction) : Point{};
        const Point axisZ = swing.extension > 0.f ? WeaponAxis(last,source,direction) : Point{};
        const bool armed = Dot(axisA,axisZ) > 0.5f;
        auto candidate = [&](Zone zone, Point p, Point q, float breadth) {
            Point at;
            const float d = SegmentGap2(a,z,p,q,at);
            const float radius = fist + breadth*size;
            if (trace) trace->candidate(zone,d,radius);
            if (d <= radius*radius && (!hit.measured || d + 0.01f < best)) {
                best = d; hit = {zone,at,false,true,-1.f}; found = true;
            }
            if (!armed || hit.measured) return;
            for (int j=1; j<=5; ++j) {
                const float step = swing.extension*j*0.2f;
                const float distance = SegmentGap2(a+axisA*step,z+axisZ*step,p,q,at);
                if (distance <= radius*radius && distance+0.01f < best) {
                    best = distance; hit = {zone,at,false,false,-1.f,true}; found = true;
                }
            }
        };
        if (!low) {
            candidate(Torso,hip,shoulder,0.11f);
            candidate(Head,b.crown,b.crown,0.07f);
        }
        for (int j=0; j<4; ++j) {
            if (low && j<2) continue;
            candidate((Zone)j,anchors[j],b.tips[j],j < 2 ? 0.052f : 0.064f);
        }
    }
    if (neck2 >= 0.f && neck2 <= neckRadius*neckRadius)
        return {Nape, nape, true,true,std::sqrt(neck2)};
    if (!found) {
        if (low || move == Down) return {left ? LeftLeg : RightLeg, (b.tips[left ? 2 : 3]+anchors[left ? 2 : 3])*0.5f, false,false,-1.f};
        if (move == Upper && std::fabs(lateral) > 0.12f*h)
            hit = {left ? LeftArm : RightArm, anchors[left ? 0 : 1], false,false,-1.f};
    }
    if (neck2 >= 0.f) hit.neckMiss = std::sqrt(neck2);
    return hit;
}
} // namespace Combat
