#include "rts_economy_ui.h"
#include "rts_save.h"
#include <cassert>
#include <iostream>
using namespace aoe;
using namespace aoe::rts;
namespace eco=aoe::rts::economy_ui;

static Match fixture(){
    Match m;m.autoOpponent=false;m.units.clear();m.nodes.clear();
    m.nodes={{{5,3},0,100},{{8,3},0,110},{{21,7},0,240},{{8,5},1,90},{{5,9},2,80}};
    m.addUnit(0,UnitKind::Crew,{5,5});m.addUnit(0,UnitKind::Crew,{6,5});
    m.addUnit(0,UnitKind::Crew,{6,6});m.addUnit(0,UnitKind::Guard,{7,6});
    m.addUnit(1,UnitKind::Crew,{22,8});
    m.addUnit(0,UnitKind::Crew,{3,5});m.units.back().hp=0;
    return m;
}
static void overview(){
    auto m=fixture();
    const auto enemy=m.units[4].id;
    auto b=m.addBuilding(1,BuildingKind::Garden,{20,8},true);
    m.nodes.push_back({{20,8},3,180,b});
    b=m.addBuilding(0,BuildingKind::Garden,{4,9},true);
    m.nodes.push_back({{4,9},3,180,b});
    m.nodes.push_back({{6,9},3,0});
    m.units[0].cargoKind=2;m.units[0].cargo=6;
    assert(m.gather(m.units[1].id,0)==Result::Ok);
    assert(m.move(m.units[2].id,{8,6})==Result::Ok);
    assert(m.gather(enemy,2)==Result::Ok);
    const auto visible=[](Cell p){return p.x<12||same(p,{20,8});};
    const auto s=eco::summarize(m,0,visible);
    assert(s.crew==3&&s.idle==1&&s.other==1&&s.building==0&&s.returning==0);
    assert(s.resources[0].collectors==1&&s.resources[0].sites==2&&s.resources[0].remaining==210);
    assert(s.resources[2].cargo==6&&s.resources[2].stock==m.teams[0].stock[2]);
    assert(s.resources[3].remaining==180&&s.resources[3].sites==1);
    assert(!eco::known(m,0,2,visible)&&!eco::known(m,0,5,visible)&&!eco::known(m,0,7,visible));
    const auto selected=eco::workers(m,0,eco::Scope::Selected,{enemy,m.units[0].id,m.units[0].id,m.units[3].id,m.units[5].id});
    assert(selected==std::vector<Id>{m.units[0].id});
}
static void assignment(){
    auto m=fixture();m.units.pop_back(); // tick() prunes dead units before saving
    const auto visible=[](Cell p){return p.x<12;};
    const Id a=m.units[0].id,b=m.units[1].id,c=m.units[2].id;
    auto initial=m.teams[0].stock;
    assert(m.move(c,{8,6})==Result::Ok);
    const auto before=m;
    auto r=eco::assign(m,0,eco::Scope::Idle,{},0,visible);
    assert(r.eligible==2&&r.assigned==2&&r.sites==2);
    assert(m.unit(c)->order==Order::Move&&m.unit(c)->goal.x==8);
    assert(eco::workNode(m,*m.unit(a))!=eco::workNode(m,*m.unit(b)));
    assert(m.unit(m.units[4].id)->order==Order::Idle&&m.teams[0].stock==initial);
    auto deterministic=before;
    eco::assign(deterministic,0,eco::Scope::Idle,{},0,visible);
    save::Snapshot snap,other;snap.match=m;other.match=deterministic;
    assert(save::encode(snap)==save::encode(other));
    assert(eco::assign(m,0,eco::Scope::Idle,{},0,visible).eligible==0);
    r=eco::assign(m,0,eco::Scope::Selected,{c,c,m.units[3].id,m.units[4].id},1,visible);
    assert(r.eligible==1&&r.assigned==1&&m.unit(c)->node==3);
    // A worker with a different cargo type first delivers it and resumes.
    m.unit(a)->cargoKind=2;m.unit(a)->cargo=5;
    r=eco::assign(m,0,eco::Scope::Selected,{a},1,visible);
    assert(r.assigned==1&&m.unit(a)->order==Order::Deliver&&m.unit(a)->resumeNode==3&&m.unit(a)->cargo==5);
    auto s=eco::summarize(m,0,visible);
    assert(s.resources[1].collectors==2&&s.resources[2].cargo==5);
    snap.match=m;
    save::Snapshot restored;assert(save::decode(save::encode(snap),restored));
    assert(restored.match.unit(a)->resumeNode==3&&restored.match.unit(a)->cargo==5);
    for(int i=0;i<600;++i){m.tick();restored.match.tick();}
    snap.match=m;
    assert(save::encode(snap)==save::encode(restored));
    assert(m.teams[0].stock[0]>initial[0]&&m.teams[0].stock[1]>initial[1]&&m.teams[0].stock[2]==initial[2]+5);
}
static void individual(){
    auto m=fixture();
    const auto visible=[](Cell p){return p.x<12;};
    assert(eco::assign(m,0,eco::Scope::Idle,{},0,visible,1).assigned==1);
    assert(eco::assign(m,0,eco::Scope::Idle,{},1,visible,1).assigned==1);
    assert(eco::assign(m,0,eco::Scope::Idle,{},2,visible,1).assigned==1);
    auto s=eco::summarize(m,0,visible);
    assert(s.idle==0&&s.resources[0].collectors==1&&s.resources[1].collectors==1&&s.resources[2].collectors==1);
}
static void blockedAndHidden(){
    auto m=fixture();
    auto id=m.units.front().id;
    auto initial=m;const auto nowhere=[](Cell){return false;};
    auto r=eco::assign(m,0,eco::Scope::Selected,{id},0,nowhere);
    assert(r.eligible==1&&r.sites==0&&r.assigned==0);
    for(auto p:Match::neighbors(m.nodes[3].cell))m.addBuilding(0,BuildingKind::Barrier,p,true);
    auto visible=[](Cell p){return same(p,{8,5});};
    r=eco::assign(m,0,eco::Scope::Selected,{id},1,visible);
    assert(r.sites==1&&r.eligible==1&&r.assigned==0&&m.unit(id)->order==Order::Idle);
    assert(eco::assign(m,0,eco::Scope::Selected,{id},4,visible).assigned==0);
    assert(m.teams[0].stock==initial.teams[0].stock);
}
int main(){
    overview();assignment();individual();blockedAndHidden();
    std::cout<<"Economy UI: visible-only summaries, idle/selected scope, deterministic allocation, cargo delivery, save continuation and blocked sites passed\n";
}
