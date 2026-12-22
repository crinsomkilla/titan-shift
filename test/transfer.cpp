#include "../src/formload.h"
#include "../src/endurance.h"
#include <cassert>
#include <cstdio>
#include <initializer_list>
#include <limits>

using namespace Transfer;

static uint8_t scout, other, ctl, pool, pool2;
static const Actor player = {&scout,&pool,2,25,5};

static void lifetimes() {
    Pending<2> q;
    Job out = {};
    const Actor form = {&other,&pool,2,741,4};
    Job first = {form,100,&ctl,nullptr,player};
    assert(q.add(first,1000) && !q.add(first,1000));
    Actor next = form;
    ++next.index;
    assert(!q.take(next,102,1000,out) && q.count == 0);
    for (Actor different : {Actor{&other,&pool,2,740,4}, Actor{&other,&pool2,2,741,4},
                            Actor{&other,&pool,3,741,4}, Actor{&scout,&pool,2,741,4}}) {
        q = {};
        assert(q.add(first,1000));
        assert(!q.take(different,110,1000,out));
    }
    q = {};
    assert(q.add(first,1000) && !q.take(form,1101,1000,out)); // recycled on timeout
    first.when = UINT32_MAX-99;
    assert(q.add(first,1000));
    assert(q.take(form,900,1000,out) && out.scout.same(player));
    assert(!q.take(form,900,1000,out));
    assert(q.add(first,1000) && !q.take(form,901,1000,out));
    assert(!q.add({},1000));
    assert(q.add(first,1000));
    Job extra = first;
    extra.who.ch = &scout;
    assert(q.add(extra,1000));
    extra.who.ch = &ctl;
    assert(!q.add(extra,1000));
    extra.when += 1001;
    assert(q.add(extra,1000) && q.count == 1);
}

static void movement() {
    Sample s = {player,&ctl,25,100,{20,1200,20},{3,0,0},false};
    assert(s.fresh(450,2) && !s.fresh(451,2) && !s.fresh(150,3));
    Sample b = s;
    b.at += 20;
    b.pos[0] += 11;
    assert(!inMotion(s,b));
    b.pos[0] += 5;
    assert(inMotion(s,b));
    b.pos[0] = s.pos[0];
    b.pos[1] += 8;
    assert(inMotion(s,b));
    b.at += 500;
    assert(!inMotion(s,b));
    Placement p;
    assert(place(s,60,p) && !p.airborne && p.fx == 1 && p.x == 120 && p.y == 1500);
    s.moving = true;
    assert(place(s,60,p) && !p.airborne && p.x == 20);
    assert(place(s,1260,p) && p.airborne && p.x == 20 && p.y == 300);
    s.face[0] = 0;
    assert(place(s,6060,p) && p.fz == 1 && p.y == -4500);
    for (float distance : {-1.f,6060.1f,std::numeric_limits<float>::quiet_NaN()})
        assert(!place(s,distance,p));
    s.pos[2] = std::numeric_limits<float>::infinity();
    assert(!place(s,50,p));
    s.pos[2] = 20;
    assert(closeEnough(s,b));
    b.pos[1] += 6500;
    assert(!closeEnough(s,b));
    b.pos[1] = s.pos[1]; b.pos[2] += 2100;
    assert(!closeEnough(s,b));
}

static void handshake() {
    for (int frames : {0,1,2,3}) for (int scoutTeam : {-1,0,1}) for (int formTeam : {-1,1})
        for (bool pinned : {false,true}) for (uint32_t ms : {0u,249u,250u}) {
            ShiftBudget budget;
            if (controlled(frames,scoutTeam,formTeam,true,pinned,ms)) budget.enter(false);
            const bool ok = frames >= 2 && scoutTeam >= 0 && formTeam >= 0 && pinned && ms < 250;
            assert(budget.charges == (ok ? 1 : 2));
            assert(budget.remaining == (ok ? 90000u : 0u));
        }
    assert(controlled(2,0,1,false,false,0));
}

static void warmup() {
    for (int mode : {0,1,2,3,5,12,14,27,28}) assert(!playable(mode,true));
    for (int mode : {4,6,7,10,11,24,26,40,50}) {
        assert(playable(mode,true));
        assert(!playable(mode,false));
    }
    StablePlay p;
    for (uint32_t now=0; now<4000; now+=100) assert(!p.frame(now,true));
    assert(p.frame(4000,true));
    assert(!p.frame(4501,true)); // stalled game
    for (uint32_t now=4600; now<8400; now+=100) assert(!p.frame(now,true));
    assert(!p.frame(8400,false) && !p.frame(8500,true)); // pause
    LoadProgress l;
    assert(l.poll(1,0) && !l.poll(1,99) && l.poll(1,100));
    assert(l.complete(0,true,2)); // full cache hit
    assert(!l.complete(6100,true,1)); // partial cache cannot skip a request
    l.requested = true;
    assert(!l.complete(6200,false,2));
    assert(!l.complete(6250,true,1) && !l.complete(12249,true,1));
    assert(l.complete(12250,true,1));
    assert(l.poll(2,12251) && !l.requested && !l.foundBank);
    FormRequest r = {player,1,0,741,24};
    assert(r.matches(player,741,24) && !r.matches(player,710,21));
    Actor otherArea = player;
    ++otherArea.world;
    assert(!r.matches(otherArea,741,24));
    ShiftQueue queue = {player,UINT32_MAX-99,741,true};
    assert(queue.keep(player,741,7899,true,true));
    assert(!queue.keep(player,741,7900,true,true));
    assert(!queue.keep(player,741,99,false,true));
    assert(!queue.keep(player,741,99,true,false));
    assert(!queue.keep(player,710,99,true,true));
    assert(!queue.keep(otherArea,741,99,true,true));
    queue.fromPad = false;
    assert(queue.keep(player,741,99,true,false));
    queue.clear();
    assert(!queue.active());
}

int main() {
    lifetimes();
    movement();
    handshake();
    warmup();
    std::puts("PASS: changed actors, deadlines, moving and airborne placement, area gates and queued input");
}
