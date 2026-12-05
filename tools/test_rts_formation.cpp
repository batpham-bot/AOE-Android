#include "rts_formation.h"
#include "rts_save.h"
#include <cassert>
#include <iostream>
#include <set>
using namespace aoe;
using namespace aoe::rts;

Match field(){
    Match m;m.autoOpponent=false;m.units.clear();m.nodes.clear();return m;
}
std::set<std::pair<int,int>> goals(const Match& m,const std::vector<Id>& ids){
    std::set<std::pair<int,int>> seen;
    for(auto id:ids){
        const auto* u=m.unit(id);assert(u&&u->order!=Order::Idle);
        assert(inside(u->goal)&&!m.blocked(u->goal));
        assert(seen.emplace(u->goal.x,u->goal.y).second);
    }
    return seen;
}
void advance(Match& m,int count){
    for(int i=0;i<count;++i){
        m.tick();
        for(const auto& u:m.units){
            assert(inside(m.cell(u))&&!m.blocked(m.cell(u)));
            for(const auto& v:m.units)if(u.id!=v.id)
                assert(distance(u.x,u.y,v.x,v.y)>=Match::separation-.0001f);
        }
    }
}
int main(){
    assert(nextFormation(nextFormation(nextFormation(Formation::Compact)))==Formation::Compact);
    // Direct slot geometry for all four headings, with partial ranks.
    for(auto direction:std::array<Cell,4>{{{1,0},{-1,0},{0,1},{0,-1}}}){
        for(auto mode:{Formation::Line,Formation::Column}){
            for(unsigned n=1;n<=60;++n){
                auto slots=formationSlots(mode,{15,9},direction.x,direction.y,n);
                std::set<std::pair<int,int>> unique;
                for(auto p:slots)assert(unique.emplace(p.x,p.y).second);
                assert(unique.size()==n);
            }
        }
    }
    const auto north=formationSlots(Formation::Column,{10,6},0,-1,3);
    assert(same(north[0],{10,6})&&same(north[2],{10,8}));
    const auto west=formationSlots(Formation::Line,{10,6},-1,0,3);
    assert(same(west[0],{10,7})&&same(west[2],{10,5}));
    Match m=field();std::vector<Id> ids;
    for(int y=2;y<=4;++y)ids.push_back(m.addUnit(0,UnitKind::Guard,{2,y}));
    const auto to=Cell{10,3};
    auto copy=m;
    auto report=moveFormation(m,0,ids,to,Formation::Line);
    assert(report.result==Result::Ok&&report.eligible==3&&report.assigned==3);
    const std::set<std::pair<int,int>> line{{10,2},{10,3},{10,4}};
    assert(goals(m,ids)==line);
    auto shuffled=ids;std::reverse(shuffled.begin(),shuffled.end());shuffled.push_back(ids.front());
    assert(moveFormation(copy,0,shuffled,to,Formation::Line).assigned==3);
    for(auto id:ids)assert(same(m.unit(id)->goal,copy.unit(id)->goal));
    advance(m,240);
    for(auto id:ids)assert(m.unit(id)->order==Order::Idle&&same(m.cell(*m.unit(id)),m.unit(id)->goal));

    m=field();ids.clear();
    for(int x=2;x<=4;++x)ids.push_back(m.addUnit(0,UnitKind::Guard,{x,3}));
    assert(moveFormation(m,0,ids,to,Formation::Column).assigned==3);
    const std::set<std::pair<int,int>> column{{8,3},{9,3},{10,3}};
    assert(goals(m,ids)==column);
    save::Snapshot a,b;a.match=m;
    assert(save::decode(save::encode(a),b));
    for(int i=0;i<200;++i){advance(a.match,1);b.match.tick();assert(save::encode(a)==save::encode(b));}
    for(auto id:ids)assert(a.match.unit(id)->order==Order::Idle);

    // Block an ideal slot. The other two must stay available and the third
    // receives a reachable nearby alternative, not an overlapping goal.
    m=field();ids.clear();
    for(int y=2;y<=4;++y)ids.push_back(m.addUnit(0,UnitKind::Guard,{2,y}));
    m.addBuilding(0,BuildingKind::Barrier,{10,3},true);
    assert(moveFormation(m,0,ids,to,Formation::Line).assigned==3);
    auto actual=goals(m,ids);
    assert(actual.count({10,2})&&actual.count({10,4})&&!actual.count({10,3}));
    advance(m,240);
    for(auto id:ids)assert(m.unit(id)->order==Order::Idle&&same(m.cell(*m.unit(id)),m.unit(id)->goal));

    // A disconnected unit must not erase its earlier order or prevent
    // the other units from moving; expose the accepted count accurately.
    m=field();ids.clear();
    ids.push_back(m.addUnit(0,UnitKind::Guard,{2,3}));
    ids.push_back(m.addUnit(0,UnitKind::Guard,{2,4}));
    const auto trapped=m.addUnit(0,UnitKind::Guard,{2,13});
    ids.push_back(trapped);
    assert(m.move(trapped,{3,13})==Result::Ok);
    for(auto p:Match::neighbors({2,13}))m.addBuilding(0,BuildingKind::Barrier,p,true);
    report=moveFormation(m,0,ids,{10,3},Formation::Line);
    assert(report.result==Result::Ok&&report.eligible==3&&report.assigned==2);
    assert(m.unit(trapped)->order==Order::Move&&same(m.unit(trapped)->goal,{3,13}));

    // Map edge, hostile IDs and duplicate IDs; a combat order must not
    // overwrite a worker's existing movement order or issue enemy orders.
    m=field();ids.clear();
    for(int y=5;y<=7;++y)ids.push_back(m.addUnit(0,UnitKind::Guard,{2,y}));
    const auto worker=m.addUnit(0,UnitKind::Crew,{2,8});
    const auto hostile=m.addUnit(1,UnitKind::Crew,{25,12});
    assert(m.move(worker,{3,8})==Result::Ok);
    auto mixed=ids;mixed.insert(mixed.end(),{worker,hostile,ids[0],99999});
    report=moveFormation(m,0,mixed,{0,6},Formation::Column,true);
    assert(report.result==Result::Ok&&report.eligible==3&&report.assigned==3);
    goals(m,ids);
    for(auto id:ids)assert(m.unit(id)->order==Order::AttackMove);
    assert(m.unit(worker)->order==Order::Move&&same(m.unit(worker)->goal,{3,8}));
    assert(m.unit(hostile)->order==Order::Idle);
    assert(moveFormation(m,0,{hostile,worker},{10,5},Formation::Line,true).result==Result::NoSelection);
    auto rejected=moveFormation(m,0,ids,{-1,2},Formation::Line);
    assert(rejected.result==Result::Blocked&&!rejected.assigned);
    assert(moveFormation(m,0,ids,{10,6},Formation::Line,true,true).assigned==3);
    for(auto id:ids)assert(m.unit(id)->order==Order::Patrol);
    a.match=m;assert(save::decode(save::encode(a),b));
    for(int i=0;i<300;++i){advance(a.match,1);b.match.tick();assert(save::encode(a)==save::encode(b));}
    for(auto mode:{Formation::Compact,Formation::Line,Formation::Column}){
        m=field();ids.clear();
        for(int y=2;y<=4;++y)ids.push_back(m.addUnit(0,UnitKind::Guard,{2,y}));
        const auto issue=[&](Cell target,bool append){
            if(mode==Formation::Compact)return m.moveGroup(ids,target,false,false,append);
            return moveFormation(m,0,ids,target,mode,false,false,append).result;
        };
        assert(issue({7,3},false)==Result::Ok);
        const auto first=goals(m,ids);
        assert(issue({11,4},true)==Result::Ok&&goals(m,ids)==first);
        std::set<std::pair<int,int>> queued;
        for(auto id:ids){
            const auto& u=*m.unit(id);
            assert(u.waypoints.size()==1);
            const auto p=u.waypoints.front().goal;
            assert(!m.blocked(p)&&queued.emplace(p.x,p.y).second);
        }
        advance(m,250);
        for(auto id:ids){
            const auto& u=*m.unit(id);
            assert(u.order==Order::Idle&&u.waypoints.empty()&&queued.count({u.goal.x,u.goal.y}));
        }
    }
    std::cout<<"Formation: ranks/files, four directions, distinct slots, obstacles, bounds, owner/crew filtering and route/patrol continuation and queued formation legs passed\n";
}
