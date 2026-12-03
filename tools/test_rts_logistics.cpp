#include "rts_economy_ui.h"
#include "rts_save.h"
#include <cassert>
#include <iostream>
using namespace aoe;
using namespace aoe::rts;
namespace eco=aoe::rts::economy_ui;

Match field(){
    Match m;m.autoOpponent=false;m.units.clear();m.nodes.clear();return m;
}
void tick(Match& m,int n){for(int i=0;i<n;++i)m.tick();}
void depletion(){
    auto m=field();
    const Id worker=m.addUnit(0,UnitKind::Crew,{5,2});
    m.nodes={{{6,2},0,2},{{8,2},0,6},{{20,7},0,50},{{5,4},2,30}};
    int stock=m.teams[0].stock[0];
    assert(m.gather(worker,0)==Result::Ok);
    bool switched=false;
    for(int i=0;i<450;++i){
        m.tick();
        const auto* u=m.unit(worker);
        switched|=u->order==Order::Gather&&u->node==1;
        const auto collected=8-m.nodes[0].remaining-m.nodes[1].remaining;
        assert(collected==u->cargo+m.teams[0].stock[0]-stock);
        assert(m.nodes[2].remaining==50&&m.nodes[3].remaining==30);
    }
    assert(switched&&m.nodes[0].remaining==0&&m.nodes[1].remaining==0);
    assert(m.teams[0].stock[0]==stock+8&&m.unit(worker)->order==Order::Idle);

    // Last full load selects a replacement while still within sight of the
    // old deposit, even if the depot is too distant to see the next source.
    m=field();const auto full=m.addUnit(0,UnitKind::Crew,{9,6});
    m.nodes={{{10,6},0,8},{{11,6},0,12}};
    assert(m.gather(full,0)==Result::Ok);
    for(int i=0;i<130&&m.unit(full)->order!=Order::Deliver;++i)m.tick();
    assert(m.unit(full)->order==Order::Deliver&&m.unit(full)->cargo==8&&m.unit(full)->resumeNode==1);
    save::Snapshot a,b;a.match=m;assert(save::decode(save::encode(a),b));
    const auto starting=m.teams[0].stock[0];
    for(int i=0;i<750;++i){
        a.match.tick();b.match.tick();assert(save::encode(a)==save::encode(b));
    }
    assert(a.match.nodes[1].remaining==0&&a.match.unit(full)->cargo==0&&a.match.teams[0].stock[0]==starting+20);
}
void targeted(){
    auto m=field();
    const auto worker=m.addUnit(0,UnitKind::Crew,{5,5});
    const auto empty=m.addUnit(0,UnitKind::Crew,{5,6});
    const auto enemy=m.addUnit(1,UnitKind::Crew,{20,9});
    const auto guard=m.addUnit(0,UnitKind::Guard,{6,6});
    const auto depot=m.addBuilding(0,BuildingKind::Depot,{10,4},true);
    const auto incomplete=m.addBuilding(0,BuildingKind::Depot,{7,3},false);
    const auto hostile=m.addBuilding(1,BuildingKind::Depot,{18,8},true);
    m.nodes={{{6,3},0,100}};
    m.unit(worker)->cargo=5;m.unit(worker)->cargoKind=0;
    m.unit(enemy)->cargo=3;m.unit(enemy)->cargoKind=1;
    assert(m.gather(worker,0)==Result::Ok);
    auto before=m.unit(worker)->route;
    assert(m.deliverTo(worker,incomplete)==Result::Invalid&&m.deliverTo(worker,hostile)==Result::Invalid);
    assert(m.unit(worker)->order==Order::Gather&&m.unit(worker)->cargo==5&&m.unit(worker)->route.size()==before.size());
    m.hit(depot,30); // a damaged but completed depot can receive cargo
    auto report=eco::deliverSelectedTo(m,0,{worker,worker,empty,guard,enemy},depot);
    assert(report.eligible==1&&report.assigned==1&&report.result==Result::Ok);
    assert(m.unit(worker)->target==depot&&m.unit(worker)->resumeNode==0);
    assert(m.unit(empty)->order==Order::Idle&&m.unit(guard)->order==Order::Idle&&m.unit(enemy)->cargo==3);
    int stock=m.teams[0].stock[0];
    for(int i=0;i<130&&m.unit(worker)->order==Order::Deliver;++i)m.tick();
    assert(m.teams[0].stock[0]==stock+5&&m.unit(worker)->order==Order::Gather&&m.unit(worker)->node==0);
    assert(m.unit(worker)->cargo==0&&m.building(depot)->hp<spec(BuildingKind::Depot).hp);
}
void recovery(){
    auto m=field();
    const auto worker=m.addUnit(0,UnitKind::Crew,{5,5});
    auto target=m.addBuilding(0,BuildingKind::Depot,{10,5},true);
    m.unit(worker)->cargo=7;m.unit(worker)->cargoKind=2;
    for(auto p:Match::neighbors({10,5}))m.addBuilding(0,BuildingKind::Barrier,p,true);
    assert(m.deliverTo(worker,target)==Result::Blocked&&m.unit(worker)->order==Order::Idle&&m.unit(worker)->cargo==7);
    target=m.addBuilding(0,BuildingKind::Depot,{7,3},true);
    assert(m.deliverTo(worker,target)==Result::Ok);
    m.hit(target,1000);m.tick();
    assert(m.unit(worker)->order==Order::Deliver&&m.unit(worker)->target==m.core(0));
    int stock=m.teams[0].stock[2];tick(m,120);
    assert(m.unit(worker)->cargo==0&&m.unit(worker)->order==Order::Idle&&m.teams[0].stock[2]==stock+7);

    // A route newly blocked after an order is accepted also falls back.
    m=field();const auto carrier=m.addUnit(0,UnitKind::Crew,{5,5});
    target=m.addBuilding(0,BuildingKind::Depot,{10,4},true);
    m.unit(carrier)->cargo=4;m.unit(carrier)->cargoKind=1;
    assert(m.deliverTo(carrier,target)==Result::Ok);
    for(auto p:Match::neighbors({10,4}))m.addBuilding(0,BuildingKind::Barrier,p,true);
    stock=m.teams[0].stock[1];tick(m,200);
    assert(m.unit(carrier)->cargo==0&&m.teams[0].stock[1]==stock+4);

    // If every alternative is inaccessible, the worker keeps the cargo
    // and can accept a fresh delivery order after a passage is reopened.
    m=field();const auto stranded=m.addUnit(0,UnitKind::Crew,{5,5});
    target=m.addBuilding(0,BuildingKind::Depot,{10,4},true);
    m.unit(stranded)->cargo=6;m.unit(stranded)->cargoKind=0;
    assert(m.deliverTo(stranded,target)==Result::Ok);
    Id gate=0;
    for(auto p:Match::neighbors(m.building(m.core(0))->cell)){
        const auto id=m.addBuilding(0,BuildingKind::Barrier,p,true);
        if(same(p,{4,6}))gate=id;
    }
    m.hit(target,1000);m.tick();
    assert(m.unit(stranded)->order==Order::Idle&&m.unit(stranded)->cargo==6);
    stock=m.teams[0].stock[0];
    m.hit(gate,1000);m.tick();
    assert(m.deliver(stranded)==Result::Ok);
    tick(m,130);
    assert(m.unit(stranded)->cargo==0&&m.teams[0].stock[0]==stock+6);
}
void ownership(){
    auto m=field();
    const auto worker=m.addUnit(0,UnitKind::Crew,{5,5});
    const auto enemyGarden=m.addBuilding(1,BuildingKind::Garden,{7,5},true);
    m.nodes={{{6,4},3,1},{{7,5},3,180,enemyGarden},{{8,4},3,4}};
    assert(m.available(1)&&!m.harvestable(0,1)&&m.harvestable(1,1));
    assert(m.gather(worker,1)==Result::Invalid);
    assert(m.gather(worker,0)==Result::Ok);
    int stock=m.teams[0].stock[3];tick(m,400);
    assert(m.nodes[1].remaining==180&&m.nodes[2].remaining==0&&m.teams[0].stock[3]==stock+5);
    // Do not discard a reachable nearby substitute when the original source
    // becomes blocked by a new construction.
    m=field();auto crew=m.addUnit(0,UnitKind::Crew,{5,5});
    m.nodes={{{8,5},0,12},{{5,3},0,12}};
    assert(m.gather(crew,0)==Result::Ok);
    for(auto p:Match::neighbors({8,5}))m.addBuilding(0,BuildingKind::Barrier,p,true);
    bool retarget=false;
    for(int i=0;i<150;++i){
        m.tick();retarget|=m.unit(crew)->order==Order::Gather&&m.unit(crew)->node==1;
    }
    assert(retarget&&m.nodes[0].remaining==12&&m.nodes[1].remaining<12);
}
int main(){
    depletion();targeted();recovery();ownership();
    std::cout<<"Logistics: visible same-kind retargeting, cargo conservation, explicit drop-off, fallback, save continuity and garden ownership passed\n";
}
