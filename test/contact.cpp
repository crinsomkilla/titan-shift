// Geometry and clip timing without game assets. Build as C++14.
#include "../src/contact.h"
#include <cassert>
#include <cstdio>
#include <initializer_list>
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
    end.valid[0] = false;
    end.root.x = 0;
    assert(!strike(clip(sample(1.f,-100),end)).nape);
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
    neckHits();
    timing();
    exposedEnemy();
    std::puts("Contact tests passed");
}
