// Geometry, attack selection and the assisted nape finish, without game assets.
#include "../src/contact.h"
#include <cassert>
#include <cstdio>
using namespace Combat;

static const Point ahead = {0,0,1};
static const BodyPoints enemy = {{0,0,0}, ahead, {0,1380,0}, 1500,
                                 {{-380,760,0},{380,760,0},{-140,0,0},{140,0,0}}};
static Contact swing(Point a, Point b, Move move = Upper) {
    const Sweep path = {{a,{}},{b,{}},{true,false}};
    return Locate(enemy,path,{0,0,-800},ahead,1700,Melee,move,2,false);
}
int main() {
    assert(FootMove(425500) && MoveFor(425500) == Low);
    assert(MoveFor(425100) == Low && MoveFor(1389601366) == Grapple);
    assert(!FootMove(485575431) && MoveFor(485575431) == Upper);
    assert(swing({-800,760,0},{-100,760,0}).zone == LeftArm);
    assert(swing({800,760,0},{100,760,0}).zone == RightArm);
    assert(swing({140,0,-500},{140,0,500},Low).zone == RightLeg);
    assert(swing({-140,0,-500},{-140,0,500},Low).zone == LeftLeg);
    assert(!swing({140,0,0},{140,0,0}).aimed);
    Contact neck = swing({-400,1245,-105},{400,1245,-105});
    assert(neck.measured && neck.zone == Nape);
    Contact far = swing({0,1000,-1000},{0,1000,-900});
    assert(!far.measured);
    const Point rear = {0,0,-1100};
    const Contact heavy = Locate(enemy,{},rear,ahead,1700,Melee,Upper,2,false);
    assert(heavy.aimed && !heavy.measured);
    assert(!Locate(enemy,{},rear,ahead,1700,Melee,Upper,1,false).aimed);
    assert(!Locate(enemy,{},rear,ahead,1700,Melee,Low,2,false).aimed);
    assert(!Locate(enemy,{},rear,ahead,1700,Blast,Body,3,true).aimed);
    assert(Locate(enemy,{},rear,ahead,15000,Shot,Upper,1,false).aimed);
    assert(!Locate(enemy,{},{400,0,-1100},ahead,15000,Shot,Upper,1,false).aimed);

    State s;
    Rules r;
    Impact hit = {1,0,Melee,Upper,heavy.zone,2,true,false,false,1.f,heavy.aimed};
    assert(!Resolve(s,hit,r).finish);
    ++hit.id;
    assert(Resolve(s,hit,r).opened);
    assert(!Resolve(s,hit,r).finish);
    ++hit.id;
    hit.rear = -1.f;
    assert(!Resolve(s,hit,r).finish);
    ++hit.id;
    hit.rear = 1.f;
    assert(Resolve(s,hit,r).finish);
    std::puts("Contact tests passed");
}
