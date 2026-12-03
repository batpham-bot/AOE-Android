#include "rts_match.h"
#include <cassert>
#include <cmath>
#include <iostream>
#include <set>
using namespace aoe;
using namespace aoe::rts;

Id first(const Match& m,int owner,UnitKind kind){
    for(const auto& u:m.units)if(u.owner==owner&&u.kind==kind&&u.hp>0)return u.id;
    return 0;
}
void tick(Match& m,int ticks){for(int i=0;i<ticks;++i)m.tick();}
void check(const Match& m){
    std::set<Id> ids;
    for(auto& t:m.teams)for(auto s:t.stock)assert(s>=0);
    for(const auto& u:m.units){
        assert(ids.insert(u.id).second&&u.hp>0&&u.hp<=spec(u.kind).hp&&u.cargo>=0&&u.cargo<=8);
        assert(std::isfinite(u.x)&&std::isfinite(u.y)&&inside(m.cell(u))&&!m.blocked(m.cell(u)));
        assert(u.next<=u.route.size());
    }
    for(const auto& b:m.buildings){
        assert(ids.insert(b.id).second&&b.hp>0&&b.hp<=spec(b.kind).hp&&inside(b.cell)&&!water(b.cell));
        assert(b.work>=0&&b.work<=spec(b.kind).work&&b.queue.size()<=3&&b.trainRemaining>=0);
    }
    for(const auto& n:m.nodes)assert(n.remaining>=0&&n.kind<4);
}
int main(){
    Match m;m.autoOpponent=false;
    assert(m.population(0)==4&&m.capacity(0)==5&&m.core(0)&&m.core(1));
    auto crew=first(m,0,UnitKind::Crew),guard=first(m,0,UnitKind::Guard);
    assert(m.move(crew,{13,2})==Result::Blocked);
    assert(m.move(crew,{4,7})==Result::Blocked);
    auto original=m.teams[0].stock;
    assert(m.construct(crew,BuildingKind::Habitat,{6,4})==Result::Blocked&&m.teams[0].stock==original);
    assert(m.construct(crew,BuildingKind::Tower,{6,6})==Result::NeedsTier);
    assert(m.construct(crew,BuildingKind::Habitat,{6,6})==Result::Ok);
    const auto habitat=m.buildingAt({6,6})->id;
    assert(m.capacity(0)==5&&!m.building(habitat)->complete()&&m.teams[0].stock[0]==original[0]-18);
    tick(m,200);
    assert(m.capacity(0)==9&&m.building(habitat)->complete());
    assert(!same(m.cell(*m.unit(crew)),{6,6}));
    // Repair is performed by a crew beside the footprint and consumes timber.
    m.hit(habitat,20);int damaged=m.building(habitat)->hp;int timber=m.teams[0].stock[0];
    assert(m.workAt(crew,habitat)==Result::Ok);tick(m,100);
    assert(m.building(habitat)->hp>damaged&&m.teams[0].stock[0]<timber);
    const int before=m.teams[0].stock[0],remaining=m.nodes[0].remaining;
    assert(m.gather(crew,0)==Result::Ok);
    tick(m,400);
    assert(m.teams[0].stock[0]>before&&m.nodes[0].remaining<remaining);
    assert(m.nodes[0].remaining+m.unit(crew)->cargo+(m.teams[0].stock[0]-before)==remaining);
    // A new move preserves carried material, and groups receive distinct destinations.
    int cargo=m.unit(crew)->cargo;
    assert(m.moveGroup({crew,guard},{10,8})==Result::Ok);
    assert(!same(m.unit(crew)->goal,m.unit(guard)->goal)&&m.unit(crew)->cargo==cargo);
    tick(m,120);
    check(m);
    // Training consumes resources immediately and reserves population; production is delayed.
    Match queue;queue.autoOpponent=false;
    assert(queue.queueUnit(0,UnitKind::Crew)==Result::Ok&&queue.queued(0)==1);
    assert(queue.queueUnit(0,UnitKind::Crew)==Result::NoCapacity&&queue.population(0)==4);
    tick(queue,99);assert(queue.population(0)==4&&queue.queued(0)==1);
    tick(queue,100);assert(queue.population(0)==5&&queue.queued(0)==0);
    // A completed job waits if every spawn tile is occupied.
    Match blocked;blocked.autoOpponent=false;
    const auto hub=blocked.core(0);
    for(auto p:Match::neighbors(blocked.building(hub)->cell))if(!blocked.occupied(p))blocked.addBuilding(0,BuildingKind::Barrier,p,true);
    assert(blocked.queueUnit(0,UnitKind::Crew)==Result::Ok);tick(blocked,150);
    assert(blocked.queued(0)==1&&blocked.building(hub)->trainRemaining==0);
    auto* worker=blocked.unit(first(blocked,0,UnitKind::Crew));
    assert(blocked.move(worker->id,{8,8})==Result::Ok);
    tick(blocked,150);assert(blocked.population(0)==5&&blocked.queued(0)==0);
    // Research and technology prerequisites.
    Match tech;tech.autoOpponent=false;
    assert(tech.queueUnit(0,UnitKind::Guard)==Result::NoProducer);
    assert(tech.queueUnit(0,UnitKind::Rover)==Result::NeedsTier);
    assert(tech.startResearch(0,Research::Tier)==Result::Ok);
    assert(tech.startResearch(0,Research::Armor)==Result::Invalid);
    tick(tech,239);assert(tech.teams[0].tier==1);
    tick(tech,1);assert(tech.teams[0].tier==2&&tech.teams[0].research==Research::None);
    Match combat;combat.autoOpponent=false;
    auto enemy= combat.core(1);combat.hit(enemy,spec(BuildingKind::Core).hp-25);
    auto ram=combat.addUnit(0,UnitKind::Ram,{24,8});
    assert(combat.attack(ram,enemy)==Result::Ok);tick(combat,160);
    assert(combat.result==1);
    combat.reset();assert(combat.result==0&&combat.population(0)==4&&combat.elapsed==0);
    combat.hit(combat.core(0),spec(BuildingKind::Core).hp);
    tick(combat,1);assert(combat.result==-1);
    // Same initial conditions and fixed tick sequence produce equal AI behavior.
    Match a,b;
    int initialNodeTotal=0;for(const auto& n:a.nodes)initialNodeTotal+=n.remaining;
    for(int i=0;i<1800;++i){a.tick();b.tick();if(i%100==0){check(a);check(b);}}
    int nodeTotal=0;for(const auto& n:a.nodes)nodeTotal+=n.remaining;
    assert(nodeTotal<initialNodeTotal&&a.hasBuilding(1,BuildingKind::Yard));
    assert(a.teams[1].stock==b.teams[1].stock&&a.units.size()==b.units.size()&&a.buildings.size()==b.buildings.size()&&a.result==b.result);
    for(size_t i=0;i<a.units.size();++i)assert(a.units[i].id==b.units[i].id&&a.units[i].x==b.units[i].x&&a.units[i].y==b.units[i].y);
    std::cout<<"RTS: movement, construction/repair, resource conservation, queues, research, victory/defeat, reset and deterministic AI passed\n";
    std::cout<<"AI turns "<<a.elapsed<<" - units "<<a.population(1)<<" - collected "<<initialNodeTotal-nodeTotal<<"\n";
}
