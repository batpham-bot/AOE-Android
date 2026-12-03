#include "field_interaction.h"
#include <cassert>
#include <iostream>
#include <string>
using namespace aoe;
namespace f=field_ui;
namespace ui=prototype_ui;
using namespace aoe::rts;

void projection(){
    for(float zoom:{.75f,1.f,1.4f,1.75f}){
        f::Camera cam{40,-25,zoom};
        for(int y=0;y<height;++y)for(int x=0;x<width;++x){
            auto p=f::project(cam,float(x),float(y));
            assert(same(f::cellAt(cam,p),{x,y}));
            assert(same(f::minimapCell(f::minimapPoint({float(x),float(y)})),{x,y}));
            auto centered=f::center(cam,{float(x),float(y)});
            p=f::project(centered,float(x),float(y));
            assert(std::abs(p.x-f::origin.x)<.01f&&std::abs(p.y-f::origin.y)<.01f);
        }
        for(float factor:{.6f,1.1f,1.6f,2.f}){
            f::Point start{320,240},mid{350,290};
            auto tile=f::unproject(cam,start);
            auto next=f::pinch(cam,start,mid,factor);
            auto after=f::project(next,tile.x,tile.y);
            assert(std::abs(after.x-mid.x)<=1.f&&std::abs(after.y-mid.y)<=1.f);
            assert(next.zoom>=.75f&&next.zoom<=1.75f);
        }
        auto pan=f::pan(cam,{300,240},{337,279});
        auto before=f::project(cam,4,7),after=f::project(pan,4,7);
        assert(std::abs(after.x-before.x-37)<1.f&&std::abs(after.y-before.y-39)<1.f);
    }
    assert(same(f::minimapCell({-100,-100}),{0,0}));
    assert(same(f::minimapCell({2000,2000}),{width-1,height-1}));
}
void gestures(){
    assert(f::worldHit(470,280,false)&&!f::worldHit(800,400,false));
    assert(!f::worldHit(5,200,false)&&!f::worldHit(480,480,false));
    assert(f::worldHit(ui::placementPanel.x,ui::placementPanel.y,false));
    assert(!f::worldHit(ui::placementPanel.x,ui::placementPanel.y,true));
    assert(f::sameTarget(ui::placementConfirm,40,145,80,150));
    assert(!f::sameTarget(ui::placementConfirm,440,145,80,150));
    assert(!f::sameTarget(ui::placementConfirm,40,145,250,150));
    assert(!f::dragged(100,100,108,108)&&f::dragged(100,100,113,100));
    Match m;m.units.clear();
    auto first=m.addUnit(0,UnitKind::Crew,{4,7});
    auto second=m.addUnit(0,UnitKind::Guard,{5,7});
    m.addUnit(1,UnitKind::Guard,{4,7});
    auto dead=m.addUnit(0,UnitKind::Crew,{4,7});m.unit(dead)->hp=0;
    auto cam=f::center({0,0,1.4f},{4,7});
    auto picked=f::boxUnits(m,cam,{520,310},{450,240});
    assert(picked==std::vector<Id>({first,second}));
    // Body rather than just its ground tile can be captured.
    picked=f::boxUnits(m,cam,{478,246},{481,266});
    assert(picked==std::vector<Id>({first}));
    assert(f::boxUnits(m,cam,{0,0},{960,80}).empty());
}
void placement(){
    Match m;const auto crew=m.units.front().id;
    const auto guard=m.units[6].id;
    const auto stock=m.teams[0].stock;const auto count=m.buildings.size();const auto id=m.nextId;
    const std::vector<Id> selected{crew};
    Cell site{5,6};
    auto kind=BuildingKind::Habitat;
    assert(f::placementReady(m,selected,kind,site,true));
    assert(!f::placementReady(m,selected,kind,site,false));
    assert(std::string(f::placementMessage(m,selected,kind,site,false))=="Khám phá vị trí trước");
    assert(!f::placementReady(m,selected,kind,{4,7},true)); // core
    assert(!f::placementReady(m,selected,kind,{5,7},true)); // crew
    assert(!f::placementReady(m,selected,kind,{6,4},true)); // resource
    assert(!f::placementReady(m,selected,kind,{13,1},true)); // water
    assert(!f::placementReady(m,selected,kind,{-1,0},true));
    assert(!f::placementReady(m,std::vector<Id>{guard},kind,site,true));
    assert(!f::placementReady(m,{},kind,site,true));
    assert(!f::placementReady(m,std::vector<Id>{m.units[3].id},kind,site,true)); // enemy
    assert(m.constructionCheck(crew,BuildingKind::Tower,site)==Result::NeedsTier);
    m.teams[0].stock={0,0,0,0};assert(m.constructionCheck(crew,kind,site)==Result::NoFunds);
    m.teams[0].stock=stock;
    // All previews are read only. Actual confirmation pays exactly once.
    assert(m.buildings.size()==count&&m.nextId==id&&m.teams[0].stock==stock&&m.unit(crew)->order==Order::Idle);
    assert(m.construct(crew,kind,site)==Result::Ok);
    assert(m.buildings.size()==count+1&&m.buildingAt(site)&&m.unit(crew)->order==Order::Build);
    for(unsigned i=0;i<4;++i)assert(m.teams[0].stock[i]==stock[i]-spec(kind).cost[i]);
    const auto paid=m.teams[0].stock;
    assert(m.construct(crew,kind,site)==Result::Blocked&&m.teams[0].stock==paid);
    // An isolated crew can pass the initial site test, but route validation
    // must reject confirmation without spending or changing the worker order.
    Match isolated;isolated.units.clear();
    auto trapped=isolated.addUnit(0,UnitKind::Crew,{3,3});
    for(auto n:Match::neighbors({3,3}))isolated.addBuilding(0,BuildingKind::Barrier,n,true);
    const auto original=isolated.teams[0].stock;
    assert(f::placementReady(isolated,{trapped},kind,{8,6},true));
    assert(isolated.construct(trapped,kind,{8,6})==Result::Blocked);
    assert(isolated.teams[0].stock==original&&!isolated.buildingAt({8,6})&&isolated.unit(trapped)->order==Order::Idle);
}
int main(){
    projection();gestures();placement();
    std::cout<<"Field interaction: projection, anchored zoom, drag targets, box selection and non-mutating placement checks passed\n";
}
