#include "rts_planner_ui.h"
#include "rts_army_ui.h"
#include "rts_save_test_utils.h"
#include "vietnamese_text.h"
#include <cassert>
#include <iostream>

using namespace aoe;
using namespace aoe::rts;
namespace p=aoe::rts::planner_ui;
namespace s=aoe::rts::save;

void trade(){
    Match m;m.autoOpponent=false;
    auto crew=m.units.front().id;
    auto initial=m.teams[0].stock;
    assert(m.construct(crew,BuildingKind::Exchange,{5,5})==Result::NeedsTier);
    assert(m.teams[0].stock==initial);
    assert(m.trade(0,0,3,10)==Result::NoProducer);
    m.teams[0].tier=2;m.teams[0].stock={160,160,160,160};
    assert(m.construct(crew,BuildingKind::Exchange,{5,5})==Result::Ok);
    const auto station=m.buildingAt({5,5})->id;
    assert(m.trade(0,0,3,10)==Result::NoProducer);
    for(int i=0;i<350&&!m.building(station)->complete();++i)m.tick();
    assert(m.building(station)->complete());
    const auto stock=m.teams[0].stock;
    assert(m.tradeOffer(0,0,3,30).result==Result::Ok);
    assert(m.tradeOffer(0,0,3,30).paid==30&&m.tradeOffer(0,0,3,30).received==18);
    assert(m.trade(0,0,3,30)==Result::Ok);
    assert(m.teams[0].stock[0]==stock[0]-30&&m.teams[0].stock[3]==stock[3]+18);
    assert(m.teams[0].stock[1]==stock[1]&&m.teams[0].stock[2]==stock[2]);
    const auto paid=m.teams[0].stock;
    assert(m.trade(0,3,1,10)==Result::CoolingDown&&m.teams[0].stock==paid);
    assert(m.trade(-1,0,1,30)==Result::Invalid&&m.trade(0,4,1,10)==Result::Invalid);
    assert(m.trade(0,0,0,10)==Result::Invalid&&m.trade(0,0,1,20)==Result::Invalid);
    auto foreign=m.addBuilding(1,BuildingKind::Exchange,{24,8},true);
    assert(m.trade(0,0,3,10,foreign)==Result::NoProducer);
    auto second=m.addBuilding(0,BuildingKind::Exchange,{5,3},true);
    assert(m.tradeOffer(0,3,0,10).station==second);
    assert(m.trade(0,3,0,10)==Result::Ok);
    assert(m.tradeOffer(0,0,1,10).station==station); // stable ID tie
    s::Snapshot snap,restored;snap.match=m;
    auto encoded=s::encode(snap);
    assert(s::decode(encoded,restored)&&s::encode(restored)==encoded);
    auto old=s::test::v10Fixture(snap);old[4]=8;s::test::repairChecksum(old);
    assert(!s::decode(old,restored));
    for(int i=0;i<Match::tradeCooldown;++i){m.tick();restored.match.tick();}
    snap.match=m;
    assert(s::encode(snap)==s::encode(restored));
    m.teams[0].stock[0]=9;
    assert(m.trade(0,0,1,10)==Result::NoFunds);
    m.teams[0].stock[0]=10;m.teams[0].stock[1]=10000000;
    assert(m.trade(0,0,1,10)==Result::Invalid);
    m.building(station)->hp=0;
    assert(m.tradeOffer(0,3,0,10).station==second);
    m.building(second)->cooldown=Match::tradeCooldown+1;snap.match=m;
    // Remove destroyed first station before serialization.
    snap.match.buildings.erase(std::remove_if(snap.match.buildings.begin(),snap.match.buildings.end(),[&](const Building& b){return b.id==station;}),snap.match.buildings.end());
    assert(!s::decode(s::encode(snap),restored));
}

void heal(){
    {
        Match built;built.autoOpponent=false;
        const auto crew=built.units.front().id;
        auto initial=built.teams[0].stock;
        assert(built.construct(crew,BuildingKind::Clinic,{5,5})==Result::NeedsTier);
        assert(built.teams[0].stock==initial);
        built.teams[0].tier=2;
        assert(built.construct(crew,BuildingKind::Clinic,{5,5})==Result::Ok);
        for(unsigned i=0;i<4;++i)assert(built.teams[0].stock[i]==initial[i]-spec(BuildingKind::Clinic).cost[i]);
        assert(!built.hasClinic(0));
        for(int i=0;i<350&&!built.hasClinic(0);++i)built.tick();
        assert(built.hasClinic(0));
    }
    Match m;m.autoOpponent=false;m.units.clear();
    const auto clinic=m.addBuilding(0,BuildingKind::Clinic,{6,7},true);
    auto a=m.addUnit(0,UnitKind::Guard,{7,7}),b=m.addUnit(0,UnitKind::Ranger,{6,8});
    auto enemy=m.addUnit(1,UnitKind::Guard,{8,7}),far=m.addUnit(0,UnitKind::Guard,{11,7});
    m.unit(a)->hp=35;m.unit(b)->hp=12;m.unit(enemy)->hp=4;m.unit(far)->hp=5;
    // Suppress combat so this test isolates the paid healing effect.
    for(auto& u:m.units)u.stance=Stance::Passive;
    m.teams[0].stock[3]=2;m.tick();
    assert(m.unit(b)->hp==18&&m.unit(a)->hp==35&&m.teams[0].stock[3]==1);
    assert(m.unit(enemy)->hp==4&&m.unit(far)->hp==5&&m.building(clinic)->cooldown==Match::clinicCooldown);
    for(int i=0;i<Match::clinicCooldown-1;++i)m.tick();
    assert(m.unit(b)->hp==18);
    m.tick();assert(m.unit(b)->hp==24&&m.teams[0].stock[3]==0);
    for(int i=0;i<Match::clinicCooldown;++i)m.tick();
    assert(m.unit(a)->hp==35&&m.unit(b)->hp==24);
    m.teams[0].stock[3]=1;
    m.unit(a)->hp=69;m.unit(b)->hp=46;
    m.tick();assert(m.unit(a)->hp==70&&m.teams[0].stock[3]==0);
    m.teams[0].stock[3]=1;
    for(int i=0;i<Match::clinicCooldown;++i)m.tick();
    assert(m.teams[0].stock[3]==1); // no unnecessary charge
    m.unit(a)->hp=20;m.building(clinic)->hp=0;m.tick();
    assert(m.unit(a)->hp==20);
}

void evacuation(){
    Match m;m.reset(Mission::TwinCrossings);m.autoOpponent=false;m.units.clear();
    auto station=m.addBuilding(0,BuildingKind::Clinic,{43,30},true);
    auto a=m.addUnit(0,UnitKind::Guard,{7,8}),b=m.addUnit(0,UnitKind::Ranger,{8,8});
    auto full=m.addUnit(0,UnitKind::Guard,{9,8}),crew=m.addUnit(0,UnitKind::Crew,{6,7});
    auto foreign=m.addUnit(1,UnitKind::Guard,{45,24});
    m.unit(a)->hp=16;m.unit(b)->hp=20;m.unit(crew)->hp=9;m.unit(foreign)->hp=8;
    for(auto& u:m.units)if(u.kind!=UnitKind::Crew)u.stance=Stance::Passive;
    assert(m.evacuate(0,{a,b,a,crew,full,foreign})==2);
    assert(m.unit(a)->order==Order::Move&&m.unit(b)->order==Order::Move);
    assert(!same(m.unit(a)->goal,m.unit(b)->goal));
    assert(m.clinicNear(0,m.unit(a)->goal.x,m.unit(a)->goal.y));
    assert(m.unit(crew)->order==Order::Idle&&m.unit(full)->order==Order::Idle&&m.unit(foreign)->order==Order::Idle);
    s::Snapshot original,restored;original.match=m;original.explored.assign(m.board().cells(),0);
    assert(s::decode(s::encode(original),restored));
    for(int i=0;i<1800;++i){m.tick();restored.match.tick();}
    original.match=m;
    assert(s::encode(original)==s::encode(restored));
    assert(m.unit(a)->hp==spec(UnitKind::Guard).hp&&m.unit(b)->hp==spec(UnitKind::Ranger).hp);
    assert(m.clinicNear(0,m.unit(a)->x,m.unit(a)->y));
    // A closed perimeter cannot be teleported across for treatment.
    Match trapped;trapped.units.clear();trapped.autoOpponent=false;
    auto isolated=trapped.addUnit(0,UnitKind::Guard,{3,3});trapped.unit(isolated)->hp=10;
    trapped.addBuilding(0,BuildingKind::Clinic,{8,6},true);
    for(auto cell:Match::neighbors({3,3}))trapped.addBuilding(0,BuildingKind::Barrier,cell,true);
    assert(trapped.evacuate(0,{isolated})==0&&trapped.unit(isolated)->order==Order::Idle);
    m.unit(a)->hp=20;m.building(station)->hp=0;
    assert(m.evacuate(0,{a})==0);
}

void supportAI(){
    Match m;m.reset(Mission::TwinCrossings,Difficulty::Veteran);
    m.elapsed=111*hz;m.teams[1].tier=2;m.teams[1].stock={130,40,40,12};
    auto station=m.addBuilding(1,BuildingKind::Exchange,{45,28},true);
    m.addBuilding(1,BuildingKind::Clinic,{47,25},true);
    auto wounded=m.addUnit(1,UnitKind::Guard,{39,27});m.unit(wounded)->hp=20;
    m.aiTick();
    assert(m.building(station)->cooldown==Match::tradeCooldown);
    assert(m.unit(wounded)->order==Order::Move);
    assert(m.clinicNear(1,m.unit(wounded)->goal.x,m.unit(wounded)->goal.y));
}
void layout(){
    using namespace aoe::prototype_ui;
    p::View v;v.change(p::Tab::Trade);
    for(unsigned i=0;i<4;++i)for(bool receive:{false,true}){
        const auto r=p::tradeResource(i,receive);
        assert(p::panel.contains(r.x,r.y)&&p::panel.contains(r.x+r.w-1,r.y+r.h-1));
        assert(p::tradeHit(r.x+2,r.y+2,receive)==int(i));
        assert(p::tradeHit(r.x+r.w,r.y,receive)==-1);
        assert(p::tradeHit(r.x,r.y,!receive)==-1);
        v.chooseResource(i,receive);
    }
    assert(v.sell==3&&v.buy==3);
    v.chooseResource(4,false);assert(v.sell==3);
    for(auto q:{p::tradeSmall,p::tradeLarge})assert(p::panel.contains(q.x,q.y)&&p::panel.contains(q.x+q.w-1,q.y+q.h-1));
    assert(vi::width("Đến trạm y tế",2)<armyHeal.w-8);
}

int main(){
    trade();heal();evacuation();supportAI();layout();
    std::cout<<"Support economy: paid trading, per-station cooldown, validation, healing priority, large-map evacuation, deterministic versioned save and touch layout passed\n";
}
