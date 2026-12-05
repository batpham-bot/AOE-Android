#include "rts_save.h"
#include "rts_groups.h"
#include <cassert>
#include <iostream>
#include <set>
using namespace aoe;
using namespace aoe::rts;
void spacing(const Match& m){
    for(std::size_t i=0;i<m.units.size();++i){
        const auto& u=m.units[i];
        assert(!m.blocked(m.cell(u)));
        for(std::size_t j=i+1;j<m.units.size();++j){
            const auto& e=m.units[j];
            assert(distance(u.x,u.y,e.x,e.y)>=Match::separation-.0001f);
        }
    }
}
void tick(Match& m,int n){
    for(int i=0;i<n;++i){m.tick();spacing(m);}
}
Match emptyField(){
    Match m;m.autoOpponent=false;m.units.clear();m.nodes.clear();return m;
}
int main(){
    // A grazing step can intersect another unit even with both endpoints clear.
    auto sweep=emptyField();
    const auto moving=sweep.addUnit(0,UnitKind::Guard,{2,2});
    const auto obstacle=sweep.addUnit(0,UnitKind::Guard,{3,2});
    sweep.unit(obstacle)->x=2.15f;
    sweep.unit(obstacle)->y=2.57f;
    assert(distance(2,2,2.15f,2.57f)>Match::separation);
    assert(distance(2.3f,2,2.15f,2.57f)>Match::separation);
    assert(!sweep.clearStep(*sweep.unit(moving),2.3f,2));
    assert(sweep.clearStep(*sweep.unit(moving),1.7f,2));

    // Equal-cost goals use input order, even when the earlier goal is visited later.
    std::vector<std::uint8_t> grid(25);
    auto route=findPathToAny(5,5,grid,{2,2},{{3,2},{1,2},{3,2},{-1,2}});
    assert(route.size()==2&&same(route.back(),{3,2}));
    grid[2*5+3]=1;
    route=findPathToAny(5,5,grid,{2,2},{{3,2},{1,2}});
    assert(route.size()==2&&same(route.back(),{1,2}));

    // Approach the far side of a stationary unit. Plan around its live cell.
    auto m=emptyField();
    auto a=m.addUnit(0,UnitKind::Guard,{2,2});
    auto b=m.addUnit(0,UnitKind::Guard,{5,2});
    assert(m.move(a,{8,2})==Result::Ok);
    assert(std::none_of(m.unit(a)->route.begin(),m.unit(a)->route.end(),[](Cell p){return same(p,{5,2});}));
    tick(m,140);
    assert(same(m.cell(*m.unit(a)),{8,2})&&same(m.cell(*m.unit(b)),{5,2}));
    // A blocked single-lane corridor must wait without discarding the order.
    m=emptyField();
    for(int x=6;x<=12;++x){
        if(x!=9)m.addBuilding(0,BuildingKind::Barrier,{x,2},true);
        m.addBuilding(0,BuildingKind::Barrier,{x,4},true);
    }
    m.addBuilding(0,BuildingKind::Barrier,{6,3},true);
    m.addBuilding(0,BuildingKind::Barrier,{12,3},true);
    m.addBuilding(0,BuildingKind::Barrier,{9,1},true);
    a=m.addUnit(0,UnitKind::Guard,{7,3});b=m.addUnit(0,UnitKind::Guard,{9,3});
    assert(m.move(a,{11,3})==Result::Ok);
    tick(m,100);
    assert(m.unit(a)->x<9&&m.unit(a)->order==Order::Move);
    save::Snapshot snapshot,restored;snapshot.match=m;
    assert(save::decode(save::encode(snapshot),restored));
    assert(m.move(b,{9,2})==Result::Ok&&restored.match.move(b,{9,2})==Result::Ok);
    for(int i=0;i<180;++i){tick(m,1);tick(restored.match,1);}
    snapshot.match=m;
    assert(save::encode(snapshot)==save::encode(restored));
    assert(same(m.cell(*m.unit(a)),{11,3}));
    // Crossing paths must route around each other instead of allowing overlap.
    m=emptyField();a=m.addUnit(0,UnitKind::Crew,{2,2});b=m.addUnit(0,UnitKind::Crew,{8,2});
    assert(m.move(a,{9,2})==Result::Ok&&m.move(b,{1,2})==Result::Ok);
    tick(m,240);assert(same(m.cell(*m.unit(a)),{9,2})&&same(m.cell(*m.unit(b)),{1,2}));
    // Nearest-first group destinations remain unique; no occupied final cell.
    m=emptyField();std::vector<Id> group;
    for(int x=1;x<5;++x)for(int y=1;y<3;++y)group.push_back(m.addUnit(0,UnitKind::Guard,{x,y}));
    auto parked=m.addUnit(0,UnitKind::Guard,{9,5});
    assert(m.moveGroup(group,{9,5})==Result::Ok);
    std::set<std::pair<int,int>> goals;
    for(auto id:group){auto* u=m.unit(id);assert(u->order==Order::Move);
        assert(!same(u->goal,m.cell(*m.unit(parked)))&&goals.emplace(u->goal.x,u->goal.y).second);}
    tick(m,500);
    for(auto id:group){auto* u=m.unit(id);assert(u->order==Order::Idle&&same(m.cell(*u),u->goal));}
    // A producer sends consecutive new units to distinct available rally cells.
    m=emptyField();m.teams[0].stock[3]=100;
    const auto hub=m.core(0);
    assert(m.setRally(0,hub,{10,3})==Result::Ok);
    for(int i=0;i<3;++i)assert(m.queueUnit(0,UnitKind::Crew,hub)==Result::Ok);
    tick(m,500);assert(m.population(0)==3&&m.queued(0)==0);
    goals.clear();for(auto& u:m.units){
        assert(u.order==Order::Idle&&goals.emplace(m.cell(u).x,m.cell(u).y).second);
        assert(std::abs(m.cell(u).x-10)<=2&&std::abs(m.cell(u).y-3)<=2);
    }
    // A short but fully occupied drop-off should not take priority over a free one.
    m=emptyField();a=m.addUnit(0,UnitKind::Crew,{3,2});
    const Id crowded=m.addBuilding(0,BuildingKind::Depot,{6,2},true);
    m.addBuilding(0,BuildingKind::Depot,{9,4},true);
    for(auto p:Match::neighbors({6,2}))m.addUnit(0,UnitKind::Guard,p);
    auto* carrier=m.unit(a);carrier->cargo=8;carrier->cargoKind=0;
    assert(m.deliver(a)==Result::Ok&&m.unit(a)->target!=crowded);
    const int wood=m.teams[0].stock[0];
    tick(m,180);assert(m.teams[0].stock[0]==wood+8&&m.unit(a)->cargo==0);
    // Legacy saves may have overlaps. They may separate when moving.
    m=emptyField();a=m.addUnit(0,UnitKind::Crew,{5,2});b=m.addUnit(0,UnitKind::Crew,{5,2});
    assert(m.move(a,{2,2})==Result::Ok&&m.move(b,{8,2})==Result::Ok);
    for(int i=0;i<10;++i)m.tick();
    tick(m,80);
    assert(same(m.cell(*m.unit(a)),{2,2})&&same(m.cell(*m.unit(b)),{8,2}));
    // Actual economy uses the same collision-aware approach for several workers.
    m.reset(Mission::SupplyCrossing);m.autoOpponent=false;
    std::vector<Id> workers;for(auto& u:m.units)if(u.owner==0&&u.kind==UnitKind::Crew)workers.push_back(u.id);
    const int start=m.teams[0].stock[3],initial=m.nodes[2].remaining;
    for(auto id:workers)assert(m.gather(id,2)==Result::Ok);
    std::set<Id> gathered;
    for(int i=0;i<1000;++i){
        tick(m,1);for(auto id:workers)if(m.unit(id)->cargo>0)gathered.insert(id);
    }
    int cargo=0;for(auto id:workers)cargo+=m.unit(id)->cargo;
    assert(gathered.size()==workers.size()&&m.teams[0].stock[3]>start);
    assert(m.nodes[2].remaining+cargo+m.teams[0].stock[3]-start==initial);
    ControlGroups groups;
    assert(groups.assign(m,0,0,workers));
    assert(groups.recall(m,0,0)==workers);
    assert(!groups.assign(m,0,0,{m.units.back().id}));
    m.hit(workers[1],1000);m.tick();
    assert(groups.recall(m,0,0).size()==2);
    groups.clear();assert(groups.recall(m,0,0).empty());
    m.reset();m.autoOpponent=false;
    auto idle=nextIdleCrew(m,0,0);assert(idle&&nextIdleCrew(m,0,idle)!=idle);
    assert(m.move(idle,{2,5})==Result::Ok);assert(nextIdleCrew(m,0,0)!=idle);
    std::cout<<"Collision spacing, detours, temporary corridor blocks, save/restore, formations, legacy overlap recovery and shared-node gathering passed\n";
}
