// Geometry and clip timing without game assets. Build as C++14.
#include "../src/contact.h"
#include <cassert>
#include <cstdio>
#include <initializer_list>
#include <random>
using namespace Combat;

static const Point ahead = {0,0,1}, behind = {0,0,-800};
static const BodyPoints enemy = {{0,0,0}, ahead, {0,1380,0}, 1500,
                                 {{-380,760,0},{380,760,0},{-140,0,0},{140,0,0}}, true};
static Sweep path(Point a, Point b) {
    return {{a,{}},{b,{}},{true,false},true};
}
static Sweep across(float y, float z) {
    return path({-400,y,z},{400,y,z});
}
static Contact strike(Sweep swing, Move move = Upper, Source source = Melee,
                      bool colossal = false, const BodyPoints& target = enemy) {
    Contact hit = Locate(target,swing,behind,ahead,1700,source,move,2,colossal);
    assert(hit.nape == (hit.zone == Nape));
    if (hit.nape) assert(hit.measured && hit.neckMiss >= 0);
    return hit;
}

static void moveSelection() {
    assert(FootMove(425500) && MoveFor(425500) == Low);
    assert(MoveFor(425100) == Down && MoveFor(1389601366) == Grapple);
    assert(!FootMove(485575431) && MoveFor(485575431) == Upper);
    for (uint32_t move : {502110187u, 427200u}) {
        assert(FootMove(move) && !BiteMove(move) && MoveFor(move) == Upper);
        assert(strike(across(1245,-105),MoveFor(move)).nape);
    }
    for (uint32_t move : {454300u, 484300u, 484600u, 484605u, 464500u}) {
        assert(BiteMove(move) && !FootMove(move) && MoveFor(move) == Upper);
        assert(strike(across(1245,-105),MoveFor(move)).nape);
    }
    assert(!BiteMove(484000) && !BiteMove(487030));
    for (uint32_t id : {434700u,434800u,465100u,2126107256u,951883014u,3469983776u})
        assert(!strike(across(1245,-105),MoveFor(id)).nape);
}

static void bodyHits() {
    assert(strike(path({-800,760,0},{-100,760,0})).zone == LeftArm);
    assert(strike(path({800,760,0},{100,760,0})).zone == RightArm);
    assert(strike(path({140,0,-500},{140,0,500}),Low).zone == RightLeg);
    assert(strike(path({-140,0,-500},{-140,0,500}),Low).zone == LeftLeg);
    assert(strike(across(1380,0)).zone == Head);
    assert(strike(across(870,0)).zone == Torso);
    assert(!strike(path({0,1000,-1000},{0,1000,-900})).measured);
    assert(!strike(path({140,0,0},{140,0,0})).measured);
    assert(strike(path({0,520,-300},{0,520,300}),Low).measured);
    assert(strike(path({0,1080,-300},{0,1080,300})).zone == Torso);
    assert(strike(path({0,1550,0},{0,1220,0}),Down).zone == Head);
    assert(strike({},Upper,Shot).zone == Torso && strike({},Upper,Throw).zone == Torso);
}

static void capsules() {
    Point on;
    assert(SegmentGap2({0,0,0},{500,0,0},{100,-600,0},{400,600,0},on) < .01f);
    assert(Length2(on-Point{250,0,0}) < .01f);
    assert(SegmentGap2({0,0,0},{10,0,0},{2,2,0},{7,2,0},on) == 4);
    assert(SegmentGap2({0,0,0},{},{2,3,0},{2,3,0},on) == 13);
    assert(SegmentGap2({},{},{1,-1,0},{1,1,0},on) == 1);
    // Compare the continuous solution with dense samples, independent
    // of which segment is the limb and which is the strike.
    std::mt19937 rng(81);
    std::uniform_real_distribution<float> dist(-400.f,400.f);
    auto point = [&]() -> Point { return {dist(rng),dist(rng),dist(rng)}; };
    for (int i=0; i<5000; ++i) {
        const Point a = point(), b = point(), p = point(), q = point();
        Point reverse;
        const float d = SegmentGap2(a,b,p,q,on);
        const float r = SegmentGap2(p,q,a,b,reverse);
        assert(std::isfinite(d) && d >= 0.f && std::fabs(d-r) < 0.6f);
        for (int j=0; j<=80; ++j) {
            const Point test = a+(b-a)*(j/80.f);
            assert(d <= Length2(test-Closest(p,q,test)) + 0.6f);
        }
    }
}

static void assistance() {
    Sweep missing = {};
    missing.inWindow = true;
    auto score = [&](Point p) { return AssistScore(missing,true,p,ahead,1600); };
    assert(AssistScore(missing,false,{0,0,900},ahead,1600) < 0.f);
    assert(score({0,0,900}) > 0.f && score({0,0,800}) < score({140,0,800}));
    assert(score({0,0,-10}) < 0 && score({0,0,1300}) < 0 && score({200,0,150}) < 0);
    assert(score({0,700,800}) < 0 && score({350,0,900}) < 0);
    missing.observed = true;
    assert(score({0,0,800}) < 0);
    assert(AssistScore(across(1599,1200),true,{0,0,800},ahead,1600) < 0.f);
    assert(FlightPath(Shot,{0,0,12000},ahead,30000));
    assert(!FlightPath(Shot,{650,0,12000},ahead,30000));
    assert(!FlightPath(Throw,{650,0,12000},ahead,30000));
    assert(FlightPath(Volley,{650,0,12000},ahead,30000));
    assert(!FlightPath(Shot,{0,0,-25},ahead,30000));
    assert(!FlightPath(Shot,{0,0,12000},ahead,4000));
    assert(WeaponExtension(3112274798u,0) == 0.f && WeaponExtension(3112274798u,2) == 450.f);
    Sweep weapon = path({-25,900,-550},{25,900,-550});
    assert(!strike(weapon).measured && !strike(weapon).weapon);
    weapon.extension = WeaponExtension(1368696913u,1);
    const Contact reach = strike(weapon);
    assert(reach.weapon && !reach.measured && !reach.nape);
    weapon.from[0].y = weapon.to[0].y = 1245.f;
    assert(!strike(weapon).nape);
}

static void relativeMotion() {
    BodyPoints old = enemy;
    old.root.x = old.crown.x = -300;
    const auto swing = path({-210,1245,-105},{-180,1245,-105});
    auto moving = [&](const BodyPoints& start, Sweep s) {
        return Locate(enemy,s,behind,ahead,1700,Melee,Upper,2,false,Movement(start,enemy));
    };
    assert(!strike(swing).nape && moving(old,swing).nape);
    Sweep clipped = swing;
    clipped.lo = .8f;
    assert(!moving(old,clipped).nape);
    old.forward = {0,0,-1};
    assert(!moving(old,across(1245,-105)).nape);
    old.root.x = -4000;
    assert(!moving(old,across(1245,-105)).nape);
}

static void neckHits() {
    // Head at 1380 cm. Nape centre at 1245 cm, 105 cm behind it.
    const Sweep neck = across(1245,-105);
    assert(strike(neck).nape && strike(neck).neckMiss == 0.f);
    assert(strike(across(1322,-105)).nape);
    assert(!strike(across(1324,-105)).nape);
    assert(!strike(across(1245,0)).nape); // passed through the front
    assert(!strike(across(1245,-255),Upper,Melee,true).nape);
    assert(!strike(across(870,0)).nape);
    assert(!strike(across(1380,0)).nape);
    const Contact empty = strike({});
    assert(!empty.nape && !empty.measured && empty.neckMiss < 0);
    assert(!strike(path({0,1245,-105},{0,1245,-105})).nape);
    assert(!Locate(enemy,neck,behind,ahead,700,Melee,Upper,2,false).nape);
    assert(!Locate(enemy,neck,behind,{0,0,-1},1700,Melee,Upper,2,false).nape);
    for (Move move : {Low, Body, Grapple}) assert(!strike(neck,move).nape);
    for (Source mode : {Shot, Throw, Area, Volley, Blast})
        assert(!strike(neck,Upper,mode,true).nape);
    for (int kind : {1,2,3})
        assert(!Locate(enemy,{},behind,ahead,1700,Melee,Upper,kind,true).nape);

    BodyPoints missing = enemy;
    missing.headValid = false;
    assert(!strike(neck,Upper,Melee,false,missing).nape);
    missing = enemy;
    missing.forward = {};
    assert(!strike(across(1245,0),Upper,Melee,false,missing).nape);

    // A simultaneous perfect torso hit must not mask a real neck contact.
    Sweep both = across(1380.f*0.63f,0);
    both.valid[1] = true;
    both.from[1] = {-400,1245,-145};
    both.to[1] = {400,1245,-145};
    const Contact hit = strike(both);
    assert(hit.nape && hit.neckMiss == 40.f);

    BodyPoints small = enemy;
    small.crown.y = 276;
    small.height = 300;
    assert(strike(across(249,-21),Upper,Melee,false,small).nape);
    assert(!strike(across(249,0),Upper,Melee,true,small).nape);
    for (uint32_t id : {3093735620u,4274006257u,2617591129u,1748100961u,425100u,434300u,464900u}) {
        const Move down = MoveFor(id);
        assert(down == Down);
        const Sweep contact = path({0,550,-21},{0,0,-21});
        assert(strike(contact,down,Melee,false,small).nape);
        assert(!strike(contact,down,Area,true,small).nape);
        assert(!strike(path({0,0,-21},{0,550,-21}),down,Melee,false,small).nape);
        assert(!strike(path({0,550,0},{0,0,0}),down,Melee,false,small).nape);
        assert(!strike(across(249,-21),down,Melee,false,small).nape);
    }
    BodyPoints turned = enemy;
    turned.forward = {1,0,0};
    const Sweep side = path({-105,1245,-400},{-105,1245,400});
    assert(Locate(turned,side,{-800,0,0},{1,0,0},1700,Melee,Upper,2,false).nape);
}

static LimbFrame sample(float t, float x) {
    return {{},{{x,1245,-105},{}},{true,false},t};
}
static void timing() {
    // A slow frame crosses both boundaries. Only its in-window portion counts.
    auto clip = [](LimbFrame a, LimbFrame b) { return ClipSwing(a,b,1.f,1.2f); };
    const Sweep crossing = clip(sample(0.96f,-400),sample(1.24f,400));
    assert(crossing.inWindow && crossing.from[0].x > -400 && crossing.to[0].x < 400);
    assert(strike(crossing).nape);
    assert(!strike(clip(sample(0.97f,-100),sample(1.03f,400))).nape); // wind-up
    assert(!strike(clip(sample(1.17f,-400),sample(1.23f,100))).nape); // recovery
    assert(!clip(sample(1.21f,-400),sample(1.25f,400)).inWindow);
    assert(!clip(sample(0.9f,-400),sample(0.96f,400)).inWindow);
    assert(!strike(clip(sample(1.1f,0),sample(1.1f,0))).nape); // first sample
    assert(!strike(clip(sample(1.1f,-400),sample(1.05f,400))).nape); // clip restart
    assert(!strike(clip(sample(0.7f,-400),sample(1.1f,400))).nape); // stale frame
    assert(!strike(clip(sample(1.1f,-2),sample(1.15f,2))).nape); // jitter
    LimbFrame end = sample(1.1f,100);
    end.root.x = 200;
    assert(!strike(clip(sample(1.f,-100),end)).nape); // moving only with the body
    assert(ClipSwing(sample(1.f,-100),end,1.f,1.2f,true).moving());
    end.valid[0] = false;
    end.root.x = 0;
    assert(!strike(clip(sample(1.f,-100),end)).nape);
    assert(ProbeAt(Melee,.8f,.91f,1,1.2f,false,false)); // pre-roll
    assert(!ProbeAt(Area,.8f,.91f,1,1.2f,false,false));
    assert(ProbeAt(Area,.91f,1.1f,1,1.2f,false,false));
    assert(!ProbeAt(Area,1.21f,1.24f,1,1.2f,false,false));
    assert(!ProbeAt(Area,1.19f,1.24f,1,1.2f,false,false));
    assert(ProbeAt(Area,.97f,1.11f,1,1.08f,false,true));
    assert(!ProbeAt(Throw,1.f,1.05f,1,1.2f,false,false));
    assert(ProbeAt(Shot,.98f,1.14f,1,1.08f,false,true)); // whole window in one frame
    assert(!ProbeAt(Shot,.4f,1.14f,1,1.08f,false,true)); // stale sample
    assert(!ProbeAt(Melee,.4f,.7f,.8f,.2f,false,true)); // already cancelled

    Windows spans;
    spans.add(1.6f,1.85f);
    spans.add(1.f,1.1f);
    spans.add(1.05f,1.2f);
    assert(spans.count == 2);
    auto portion = [&](float start, float end) {
        return ClipSwing(sample(start,-300),sample(end,300),1.f,1.85f,false,&spans);
    };
    assert(strike(portion(1.01f,1.18f)).nape);
    assert(!portion(1.31f,1.48f).inWindow);
    assert(!strike(portion(1.15f,1.42f)).nape); // the middle of the path is in the gap
    assert(strike(portion(1.68f,1.81f)).nape);
    spans.add(1.15f,1.7f);
    assert(spans.count == 1 && strike(portion(1.31f,1.48f)).nape);

    MissTrace trace;
    Locate(enemy,across(1245,-560),behind,ahead,1700,Melee,Upper,2,false,{},&trace);
    assert(trace.gap > 100.f && trace.neck > 450.f);
    Locate(enemy,across(1245,-105),behind,ahead,1700,Melee,Upper,2,false,{},&trace);
    assert(trace.gap == 0.f && trace.neck == 0.f);
}

static void exposedEnemy() {
    // Replay the original failure: two heavy body blows open the nape.
    // No extra aligned attack gets a finish on a miss, the head or the torso.
    State state;
    Rules rules;
    auto heavy = [&](uint32_t id, Sweep swing, bool rear = true) {
        const Point origin = rear ? behind : behind * -1.f;
        const Point direction = rear ? ahead : ahead * -1.f;
        const Contact c = Locate(enemy,swing,origin,direction,1700,Melee,Upper,2,false);
        const Point delta = enemy.root-origin;
        const float angle = Rear(enemy.forward.x,enemy.forward.z,delta.x,delta.z);
        const Impact h = {id,id*100,Melee,Upper,c.zone,2,true,false,angle,
                          c.nape && c.measured && swing.inWindow,741,id};
        return Resolve(state,h,rules);
    };
    const Sweep torso = across(870,0), neck = across(1245,-105);
    assert(!heavy(1,torso).finish);
    assert(heavy(2,torso).opened);
    assert(!heavy(2,neck).accepted); // opening blow can't finish on follow-through
    assert(!heavy(3,{}).finish);
    assert(!heavy(4,across(1380,0)).finish);
    assert(!heavy(5,neck,false).finish);
    assert(!heavy(6,torso).finish);
    assert(heavy(6,neck).finish); // a later swing brushes the torso then reaches the nape
    assert(!heavy(6,neck).accepted);
}
int main() {
    moveSelection();
    bodyHits();
    capsules();
    assistance();
    relativeMotion();
    neckHits();
    timing();
    exposedEnemy();
    std::puts("Contact tests passed");
}
