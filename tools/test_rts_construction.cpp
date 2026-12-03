#include "rts_construction_ui.h"
#include "rts_save.h"
#include <cassert>
#include <iostream>
using namespace aoe::rts;
namespace build=construction_ui;
Match fixture(){Match m;m.autoOpponent=false;m.units.clear();m.nodes.clear();return m;}
void cancellation(){
    auto m=fixture();
    const auto worker=m.addUnit(0,UnitKind::Crew,{7,6});
    const auto a=m.addUnit(0,UnitKind::Crew,{8,4});
    const auto b=m.addUnit(0,UnitKind::Crew,{10,6});
    const auto c=m.addUnit(0,UnitKind::Crew,{8,8});
    const auto d=m.addUnit(0,UnitKind::Crew,{11,7});
    const auto busy=m.addUnit(0,UnitKind::Crew,{5,6});
    const auto enemy=m.addUnit(1,UnitKind::Crew,{21,8});
    m.unit(a)->cargoKind=1;m.unit(a)->cargo=6;
    assert(m.move(busy,{5,10})==Result::Ok);
    const auto initial=m.teams[0].stock;
    assert(m.construct(worker,BuildingKind::Habitat,{8,6})==Result::Ok);
    const auto id=m.unit(worker)->target;
    const auto paid=m.teams[0].stock;
    for(unsigned i=0;i<4;++i)assert(paid[i]==initial[i]-spec(BuildingKind::Habitat).cost[i]);
    const auto pre=build::inspect(m,0,id);
    assert(pre.result==Result::Ok&&pre.assigned==1&&pre.idle==4&&pre.slots==4);
    auto copy=m;auto assigned=build::sendIdle(m,0,id);
    assert(assigned.result==Result::Ok&&assigned.sent==3);
    assert(build::sendIdle(copy,0,id).sent==3);
    save::Snapshot snap,other;snap.match=m;other.match=copy;assert(save::encode(snap)==save::encode(other));
    assert(build::sendIdle(m,0,id).result==Result::Blocked);
    assert(m.unit(a)->order==Order::Build&&m.unit(b)->order==Order::Build&&m.unit(c)->order==Order::Build);
    assert(m.unit(d)->order==Order::Idle&&m.unit(enemy)->order==Order::Idle&&m.unit(busy)->order==Order::Move);
    assert(m.unit(a)->cargo==6&&m.teams[0].stock==paid);
    for(int i=0;i<20;++i)m.tick();
    const int work=m.building(id)->work;const auto& info=spec(BuildingKind::Habitat);
    assert(work>0&&work<info.work);
    const auto refund=m.constructionRefund(0,id);
    for(unsigned i=0;i<4;++i)assert(refund[i]==info.cost[i]*(info.work-work)/info.work);
    assert(m.cancelConstruction(1,id)==Result::Invalid);
    const auto next=m.nextId;
    assert(m.cancelConstruction(0,id)==Result::Ok&&!m.blocked({8,6})&&m.nextId==next&&!m.building(id));
    for(unsigned i=0;i<4;++i)assert(m.teams[0].stock[i]==paid[i]+refund[i]);
    for(auto w:{worker,a,b,c})assert(m.unit(w)->order==Order::Idle&&m.unit(w)->target==0);
    assert(m.unit(a)->cargo==6&&m.unit(a)->cargoKind==1);
    const auto stock=m.teams[0].stock;
    assert(m.cancelConstruction(0,id)==Result::Invalid&&m.teams[0].stock==stock);
    snap.match=m;assert(save::decode(save::encode(snap),other));
    assert(save::encode(snap)==save::encode(other));
    assert(m.cancelConstruction(0,m.core(0))==Result::Invalid);
    // Unstarted site refunds the whole charge, without reusing its ID.
    assert(m.construct(worker,BuildingKind::Habitat,{8,6})==Result::Ok);
    const auto fresh=m.unit(worker)->target;
    assert(fresh==next&&m.cancelConstruction(0,fresh)==Result::Ok&&m.teams[0].stock==stock);
}
void repairs(){
    auto m=fixture();
    const auto worker=m.addUnit(0,UnitKind::Crew,{7,6});
    const auto site=m.addBuilding(0,BuildingKind::Depot,{8,6},true);
    assert(build::inspect(m,0,site).result==Result::Invalid);
    m.hit(site,45);const auto hp=m.building(site)->hp;
    assert(m.cancelConstruction(0,site)==Result::Invalid);
    const int wood=m.teams[0].stock[0];
    m.teams[0].stock[0]=0;
    assert(build::sendIdle(m,0,site).result==Result::NoFunds);
    m.teams[0].stock[0]=wood;
    assert(build::sendIdle(m,1,site).result==Result::Invalid);
    assert(build::sendIdle(m,0,site).sent==1);
    assert(m.unit(worker)->order==Order::Repair&&build::sendIdle(m,0,site).result==Result::NoSelection);
    for(int i=0;i<70;++i)m.tick();
    assert(m.building(site)->hp>hp&&m.teams[0].stock[0]<wood);
    auto blocked=fixture();
    const auto remote=blocked.addBuilding(0,BuildingKind::Depot,{8,6},false);
    blocked.addUnit(0,UnitKind::Crew,{5,5});
    for(auto p:Match::neighbors({8,6}))blocked.addBuilding(0,BuildingKind::Barrier,p,true);
    assert(build::sendIdle(blocked,0,remote).result==Result::Blocked);
}
int main(){cancellation();repairs();std::cout<<"Construction: bounded support, deterministic worker choice, repair, proportional refund, immediate safe save and duplicate/foreign cancellation rejected\n";}
