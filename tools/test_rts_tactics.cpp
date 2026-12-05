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
void escortMovement(){
    save::Snapshot snapshot,restored;
    auto& m=snapshot.match;m=fixture();
    const auto leader=m.addUnit(0,UnitKind::Crew,{9,8});
    const auto guard=m.addUnit(0,UnitKind::Guard,{6,8});
    const auto ranger=m.addUnit(0,UnitKind::Ranger,{6,9});
    for(int x=11;x<=16;++x){
        m.addBuilding(0,BuildingKind::Barrier,{x,7},true);
        m.addBuilding(0,BuildingKind::Barrier,{x,9},true);
    }
    assert(m.move(leader,{20,8})==Result::Ok&&m.move(leader,{20,11},false,true)==Result::Ok);
    assert(m.escort(0,guard,ranger)==Result::Ok);
    assert(m.escort(0,ranger,guard)==Result::Invalid&&m.unit(ranger)->order==Order::Idle);
    assert(m.escort(0,guard,leader)==Result::Ok&&m.escort(0,ranger,leader)==Result::Ok);
    assert(m.escort(1,guard,leader)==Result::NoSelection);
    assert(m.escort(0,leader,guard)==Result::NoSelection);
    assert(m.escort(0,guard,guard)==Result::Invalid);
    assert(m.escort(0,guard,m.core(1))==Result::Invalid);
    assert(m.unit(guard)->target==leader&&m.unit(guard)->order==Order::Escort);
    for(int i=0;i<75;++i)m.tick();
    const auto checkpoint=save::encode(snapshot);
    assert(checkpoint.at(4)==15&&save::decode(checkpoint,restored)&&save::encode(restored)==checkpoint);
    auto invalid=snapshot;
    invalid.match.unit(guard)->target=ranger;invalid.match.unit(ranger)->target=guard;
    assert(!save::decode(save::encode(invalid),restored)&&save::encode(restored)==checkpoint);
    invalid=snapshot;invalid.match.unit(guard)->target=m.core(0);
    assert(!save::decode(save::encode(invalid),restored));
    for(int i=0;i<320;++i){
        m.tick();restored.match.tick();
        assert(save::encode(snapshot)==save::encode(restored));
        for(const auto& u:m.units)for(const auto& e:m.units)
            if(u.id!=e.id)assert(distance(u.x,u.y,e.x,e.y)>=Match::separation-.0001f);
    }
    const auto& arrived=*m.unit(leader);
    assert(same(m.cell(arrived),{20,11})&&arrived.order==Order::Idle);
    for(auto id:{guard,ranger}){
        const auto& u=*m.unit(id);
        assert(u.order==Order::Escort&&u.target==leader);
        assert(distance(u.x,u.y,arrived.x,arrived.y)<=Match::escortRadius&&!m.moving(u));
    }
    assert(m.stop(guard)==Result::Ok&&m.unit(guard)->order==Order::Idle);
    m.hit(leader,1000);m.tick();
    assert(m.unit(ranger)->order==Order::Idle&&save::encode(snapshot).at(4)==12);
}
void escortCombat(){
    auto m=fixture();
    const auto leader=m.addUnit(0,UnitKind::Crew,{8,7});
    const auto ranger=m.addUnit(0,UnitKind::Ranger,{8,9});
    const auto hostile=m.addUnit(1,UnitKind::Crew,{10,9});
    const auto structure=m.addBuilding(1,BuildingKind::Depot,{8,11},true);
    assert(m.setStance(0,ranger,Stance::Passive)==Result::Ok);
    assert(m.escort(0,ranger,hostile)==Result::Invalid&&m.escort(0,ranger,leader)==Result::Ok);
    m.tick();
    assert(m.unit(hostile)->hp<spec(UnitKind::Crew).hp&&m.unit(ranger)->order==Order::Escort);
    m.hit(hostile,1000);
    for(int i=0;i<75;++i)m.tick();
    assert(m.building(structure)->hp==spec(BuildingKind::Depot).hp);
    assert(m.move(ranger,{7,9})==Result::Ok&&m.unit(ranger)->target==0);

    auto wall=fixture();
    const auto worker=wall.addUnit(0,UnitKind::Crew,{8,10});
    const auto escort=wall.addUnit(0,UnitKind::Guard,{6,10});
    wall.addBuilding(0,BuildingKind::Barrier,{7,10},true);
    assert(wall.escort(0,escort,worker)==Result::Ok);
    wall.tick();
    assert(wall.moving(*wall.unit(escort)));
    for(int i=0;i<85;++i)wall.tick();
    assert(wall.escortSlot(wall.cell(*wall.unit(escort)),*wall.unit(worker)));

    // A unit can die after its escort already took its turn in the same tick.
    save::Snapshot lastTick,restored;lastTick.match=fixture();
    auto& lost=lastTick.match;
    const auto courier=lost.addUnit(0,UnitKind::Crew,{8,7});
    const auto protector=lost.addUnit(0,UnitKind::Guard,{8,8});
    const auto attacker=lost.addUnit(1,UnitKind::Ranger,{12,7});
    lost.unit(courier)->hp=1;
    lost.nodes.push_back({{3,5},0,100});
    const auto core=lost.core(0);
    assert(lost.setResourceRally(0,core,0)==Result::Ok);
    assert(lost.escort(0,protector,courier)==Result::Ok);
    assert(lost.attack(attacker,courier)==Result::Ok);
    lost.tick();
    assert(!lost.unit(courier)&&lost.unit(protector)->order==Order::Escort);
    const auto encoded=save::encode(lastTick);
    assert(encoded.at(4)==15&&save::decode(encoded,restored));
    assert(restored.match.building(core)->rallyNode==0);
    lost.tick();restored.match.tick();
    assert(lost.unit(protector)->order==Order::Idle&&save::encode(lastTick)==save::encode(restored));
    assert(save::encode(restored).at(4)==14);
}
void fogAttack(){
    save::Snapshot snapshot,restored;
    auto& m=snapshot.match;m=fixture();
    const auto ranger=m.addUnit(0,UnitKind::Ranger,{3,8});
    const auto enemy=m.addUnit(1,UnitKind::Crew,{15,8});
    assert(m.move(ranger,{5,8})==Result::Ok);
    assert(m.attack(ranger,enemy,true)==Result::Invalid);
    assert(m.unit(ranger)->order==Order::Move&&!m.unit(ranger)->lastSeenTarget);
    const auto scout=m.addUnit(0,UnitKind::Crew,{11,8});
    assert(m.visibleTo(0,{15,8})&&m.attack(ranger,enemy,true)==Result::Ok);
    for(int i=0;i<20;++i)m.tick();

    // Both enemy positions are outside vision. Changing between them cannot
    // affect where the ranger walks while searching the last known position.
    m.unit(enemy)->x=22;m.unit(enemy)->y=8;
    m.hit(scout,1000);m.tick();
    assert(!m.visibleTo(0,{22,8})&&m.unit(ranger)->lastSeenTarget);
    assert(same(*m.unit(ranger)->lastSeenTarget,{15,8}));
    const auto mid=save::encode(snapshot);
    assert(mid.at(4)==16&&save::decode(mid,restored)&&save::encode(restored)==mid);
    auto corrupt=snapshot;
    corrupt.match.unit(ranger)->order=Order::Move;
    assert(!save::decode(save::encode(corrupt),restored)&&save::encode(restored)==mid);
    corrupt=snapshot;
    corrupt.match.unit(ranger)->lastSeenTarget=aoe::Cell{100,8};
    assert(!save::decode(save::encode(corrupt),restored));
    auto hiddenElsewhere=m;
    hiddenElsewhere.unit(enemy)->x=23;hiddenElsewhere.unit(enemy)->y=11;
    bool searched=false;
    for(int i=0;i<140;++i){
        m.tick();restored.match.tick();hiddenElsewhere.tick();
        const auto& u=*m.unit(ranger);
        const auto& other=*hiddenElsewhere.unit(ranger);
        assert(u.x==other.x&&u.y==other.y&&u.order==other.order);
        assert(save::encode(snapshot)==save::encode(restored));
        searched|=u.order==Order::Attack&&m.moving(u)&&same(u.route.back(),{15,8});
    }
    assert(searched&&m.unit(ranger)->order==Order::Idle);
    assert(!m.unit(ranger)->lastSeenTarget&&m.unit(enemy)->hp==spec(UnitKind::Crew).hp);
    assert(Match::inSight(m.unit(ranger)->x,m.unit(ranger)->y,Match::unitSight(UnitKind::Ranger),{15,8}));
    assert(save::encode(snapshot).at(4)==12);

    // A second observer can reveal the target again before the search ends.
    assert(save::decode(mid,restored));
    auto& reacquired=restored.match;
    reacquired.addUnit(0,UnitKind::Crew,{18,8});
    reacquired.tick();
    assert(reacquired.unit(ranger)->lastSeenTarget);
    assert(same(*reacquired.unit(ranger)->lastSeenTarget,{22,8}));
    assert(reacquired.unit(ranger)->order==Order::Attack);
    assert(reacquired.stop(ranger)==Result::Ok&&!reacquired.unit(ranger)->lastSeenTarget);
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
int main(){stances();rangedApproach();meleeApproach();waypoints();escortMovement();escortCombat();fogAttack();management();std::cout<<"Tactics: idle stances, explicit orders, reachable firing positions, waypoint orders and v12 migration, escort orders, fog-limited attacks, army filtering, retreat, v6 saves and v5 migration passed\n";}
