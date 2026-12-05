#include "rts_army_ui.h"
#include "rts_save_test_utils.h"
#include <cassert>
#include <iostream>
using namespace aoe::rts;
namespace army=army_ui;
Match fixture(){Match m;m.autoOpponent=false;m.units.clear();m.nodes.clear();return m;}
void stances(){
    auto m=fixture();
    const auto soldier=m.addUnit(0,UnitKind::Ranger,{7,6});
    const auto enemy=m.addUnit(1,UnitKind::Crew,{9,6});
    const auto site=m.addBuilding(1,BuildingKind::Depot,{9,8},true);
    assert(m.attack(soldier,m.core(0))==Result::Invalid);
    assert(m.setStance(0,enemy,Stance::Passive)==Result::NoSelection);
    assert(m.setStance(0,soldier,static_cast<Stance>(3))==Result::Invalid);
    m.tick();assert(m.unit(enemy)->hp<spec(UnitKind::Crew).hp);
    m.hit(enemy,1000);m.tick();
    for(int i=0;i<30;++i)m.tick();
    assert(m.building(site)->hp==spec(BuildingKind::Depot).hp);
    assert(m.setStance(0,soldier,Stance::Assault)==Result::Ok);
    m.tick();assert(m.building(site)->hp<spec(BuildingKind::Depot).hp);
    const auto other=m.addUnit(1,UnitKind::Crew,{8,6});
    assert(m.setStance(0,soldier,Stance::Passive)==Result::Ok);
    const auto hp=m.building(site)->hp;
    for(int i=0;i<40;++i)m.tick();
    assert(m.unit(other)->hp==spec(UnitKind::Crew).hp&&m.building(site)->hp==hp);
    assert(m.attack(soldier,other)==Result::Ok);m.tick();
    assert(m.unit(other)->hp<spec(UnitKind::Crew).hp);
    assert(m.stop(soldier)==Result::Ok&&m.unit(soldier)->stance==Stance::Passive);
    assert(m.move(soldier,{11,6},true)==Result::Ok);
    for(int i=0;i<30;++i)m.tick();
    assert(!m.unit(other)||m.unit(other)->hp<=spec(UnitKind::Crew).hp-14);
    assert(m.stop(soldier)==Result::Ok);
    auto hpBefore=m.building(site)->hp;
    assert(m.patrol(soldier,{7,10})==Result::Ok);
    for(int i=0;i<160;++i)m.tick();
    assert(!m.building(site)||m.building(site)->hp<hpBefore);
}
void rangedApproach(){
    auto open=fixture();
    const auto archer=open.addUnit(0,UnitKind::Ranger,{4,8});
    open.addBuilding(1,BuildingKind::Depot,{10,8},true);
    const auto shot=open.attackRoute(*open.unit(archer),10,8);
    const auto adjacent=open.routeFor(*open.unit(archer),{10,8},true);
    assert(!shot.empty()&&shot.size()<adjacent.size());
    assert(distance(float(shot.back().x),float(shot.back().y),10,8)<=spec(UnitKind::Ranger).range);

    auto m=fixture();
    const auto target=m.addBuilding(1,BuildingKind::Depot,{10,8},true);
    for(auto p:Match::neighbors({10,8}))m.addBuilding(1,BuildingKind::Barrier,p,true);
    const auto ranger=m.addUnit(0,UnitKind::Ranger,{4,8});
    const auto melee=m.addUnit(0,UnitKind::Guard,{4,10});
    assert(m.routeFor(*m.unit(ranger),{10,8},true).empty());
    assert(m.attack(ranger,target)==Result::Ok&&m.attack(melee,target)==Result::Ok);
    m.tick();assert(!m.unit(ranger)->route.empty()&&m.unit(melee)->route.empty());
    for(int i=0;i<90;++i)m.tick();
    assert(m.building(target)->hp<spec(BuildingKind::Depot).hp);
    assert(distance(m.unit(ranger)->x,m.unit(ranger)->y,10,8)<=spec(UnitKind::Ranger).range);
    assert(distance(m.unit(melee)->x,m.unit(melee)->y,10,8)>spec(UnitKind::Guard).range);
    assert(!m.blocked(m.cell(*m.unit(ranger))));
}
void meleeApproach(){
    auto m=fixture();
    const auto attacker=m.addUnit(0,UnitKind::Guard,{6,8});
    const auto target=m.addUnit(1,UnitKind::Crew,{10,8});
    m.unit(target)->x=10.49f;
    assert(m.attack(attacker,target)==Result::Ok);
    m.tick();
    const auto& route=m.unit(attacker)->route;
    assert(!route.empty()&&!same(route.back(),{9,8}));
    assert(distance(route.back().x,route.back().y,10.49f,8)<=spec(UnitKind::Guard).range);
    for(int i=0;i<65;++i)m.tick();
    assert(m.unit(target)&&m.unit(target)->hp<spec(UnitKind::Crew).hp);
}
void waypoints(){
    save::Snapshot snapshot,restored;snapshot.match=fixture();
    auto& m=snapshot.match;
    const auto guard=m.addUnit(0,UnitKind::Guard,{2,3});
    const auto worker=m.addUnit(0,UnitKind::Crew,{2,5});
    const auto enemy=m.addUnit(1,UnitKind::Crew,{8,4});
    m.nodes.push_back({{5,6},0,100});
    assert(m.gather(worker,0)==Result::Ok);
    assert(m.move(worker,{6,5},false,true)==Result::Invalid);
    assert(m.unit(worker)->order==Order::Gather);
    assert(m.move(worker,{6,5},true,true)==Result::Invalid);

    assert(m.move(guard,{6,3},false,true)==Result::Ok);
    assert(m.move(guard,{8,3},true,true)==Result::Ok);
    assert(m.move(guard,{9,4},false,true)==Result::Ok);
    assert(m.move(guard,{10,7},false,true)==Result::Ok);
    assert(m.unit(guard)->order==Order::Move&&same(m.unit(guard)->goal,{6,3}));
    assert(m.unit(guard)->waypoints.size()==3&&m.unit(guard)->waypoints.front().engage);
    // An accepted destination can become blocked before its turn.
    m.addBuilding(0,BuildingKind::Barrier,{9,4},true);
    for(int i=0;i<13;++i)m.tick();
    const auto saved=save::encode(snapshot);
    assert(save::decode(saved,restored)&&save::encode(restored)==saved);
    save::Snapshot migrated;
    assert(save::decode(save::test::v11Fixture(snapshot),migrated));
    assert(migrated.match.unit(guard)->waypoints.empty()&&same(migrated.match.unit(guard)->goal,{6,3}));
    const auto tail=saved.size()-4-snapshot.explored.size()-save::test::waypointTailBytes(snapshot);
    for(const auto offset:{tail,tail+4,tail+12}){
        auto bad=saved;bad[offset]=255;save::test::repairChecksum(bad);
        assert(!save::decode(bad,restored)&&save::encode(restored)==saved);
    }
    bool attackedOnRoute=false,skipped=true;
    for(int i=0;i<260;++i){
        m.tick();restored.match.tick();
        assert(save::encode(restored)==save::encode(snapshot));
        const auto& u=*m.unit(guard);
        attackedOnRoute|=u.order==Order::AttackMove&&same(u.goal,{8,3});
        skipped&=!same(u.goal,{9,4});
    }
    assert(attackedOnRoute&&!m.unit(enemy)&&skipped&&m.unit(guard)->order==Order::Idle);
    assert(same(m.cell(*m.unit(guard)),{10,7}));

    assert(m.move(guard,{11,7})==Result::Ok);
    for(unsigned i=0;i<waypointLimit;++i)assert(m.move(guard,{12,7+int(i%2)},false,true)==Result::Ok);
    assert(m.move(guard,{12,6},false,true)==Result::QueueFull);
    assert(m.move(guard,{9,4})==Result::Blocked&&m.unit(guard)->waypoints.size()==waypointLimit);
    assert(m.move(guard,{12,6})==Result::Ok&&m.unit(guard)->waypoints.empty());
    assert(m.move(guard,{12,7},false,true)==Result::Ok);
    assert(m.stop(guard)==Result::Ok&&m.unit(guard)->waypoints.empty());
}
void management(){
    save::Snapshot s,restored;s.match=fixture();auto& m=s.match;
    const auto crew=m.addUnit(0,UnitKind::Crew,{8,4});
    const auto a=m.addUnit(0,UnitKind::Guard,{9,4});
    const auto b=m.addUnit(0,UnitKind::Ranger,{10,4});
    const auto enemy=m.addUnit(1,UnitKind::Guard,{20,4});
    m.unit(a)->hp=35;m.unit(b)->hp=24;
    m.addUnit(0,UnitKind::Guard,{11,4});m.units.back().hp=0;
    const auto summary=army::summarize(m,0,{a,a,enemy});
    assert(summary[1].count==1&&summary[1].selected==1&&summary[1].hp==35&&summary[1].maxHp==70);
    assert(summary[1].wounded==1&&summary[2].wounded==0&&summary[0].idle==1);
    assert(army::byKind(m,0,UnitKind::Guard)==std::vector<Id>{a});
    assert(army::combat(m,0,true)==std::vector<Id>{a});
    assert((army::combat(m,0)==std::vector<Id>{a,b}));
    assert(army::applyStance(m,0,{crew,a,a,b,enemy},Stance::Assault)==2);
    assert(army::allStance(m,0,{crew,a,b,enemy},Stance::Assault));
    assert(m.setStance(0,crew,Stance::Passive)==Result::NoSelection);
    assert(army::retreat(m,0,{a,b,crew,enemy})==Result::Ok);
    assert(m.unit(a)->order==Order::Move&&m.unit(b)->order==Order::Move);
    assert(!same(m.unit(a)->goal,m.unit(b)->goal)&&m.unit(crew)->order==Order::Idle);
    assert(m.unit(enemy)->order==Order::Idle&&m.unit(a)->hp==35);
    assert(m.unit(a)->stance==Stance::Assault&&m.unit(b)->stance==Stance::Assault);
    m.tick(); // remove the dead guard before encoding
    assert(m.setStance(0,b,Stance::Passive)==Result::Ok);
    assert(m.patrol(b,{10,10})==Result::Ok);
    s.selection={a,b};s.formation=Formation::Column;assert(s.squads.assign(m,0,1,s.selection));
    const auto bytes=save::encode(s);
    assert(save::decode(bytes,restored)&&save::encode(restored)==bytes);
    assert(restored.match.unit(a)->stance==Stance::Assault&&restored.match.unit(b)->stance==Stance::Passive);
    assert(restored.match.unit(b)->order==Order::Patrol&&restored.formation==Formation::Column);
    auto bad=bytes;const auto start=bytes.size()-4-s.explored.size()-save::test::waypointTailBytes(s)-save::statsTailBytes-save::researchTailBytes-4*m.units.size();
    bad[start]=2;save::test::repairChecksum(bad); // civilian passive stance
    assert(!save::decode(bad,restored)&&save::encode(restored)==bytes);
    bad=bytes;bad[start+4]=3;save::test::repairChecksum(bad);
    assert(!save::decode(bad,restored)&&save::encode(restored)==bytes);
    for(int i=0;i<180;++i){m.tick();restored.match.tick();assert(save::encode(s)==save::encode(restored));}
    const auto legacy=save::test::v5Fixture(s);
    assert(save::decode(legacy,restored));
    for(const auto& u:restored.match.units)assert(u.stance==Stance::Defensive);
    assert(restored.selection==s.selection&&restored.formation==s.formation&&restored.match.unit(b)->order==Order::Patrol);
    assert(save::test::v5Fixture(restored)==legacy);
}
int main(){stances();rangedApproach();meleeApproach();waypoints();management();std::cout<<"Tactics: idle stances, explicit orders, reachable firing positions, waypoint orders and v12 migration, army filtering, retreat, v6 saves and v5 migration passed\n";}
