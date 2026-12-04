#include "rts_save.h"
#include "rts_save_test_utils.h"
#include <cassert>
#include <iostream>
#include <set>
using namespace aoe;
using namespace aoe::rts;

Match field(){
    Match m;m.autoOpponent=false;m.units.clear();m.nodes.clear();return m;
}
void checksum(save::Bytes& b){
    const auto h=save::checksum(b,b.size()-4);
    for(unsigned i=0;i<4;++i)b[b.size()-4+i]=std::uint8_t(h>>(8*i));
}
void spacing(const Match& m){
    for(std::size_t i=0;i<m.units.size();++i){
        const auto& u=m.units[i];assert(!m.blocked(m.cell(u)));
        for(std::size_t j=i+1;j<m.units.size();++j){
            const auto& e=m.units[j];
            assert(distance(u.x,u.y,e.x,e.y)>=Match::separation-.0001f);
        }
    }
}
int main(){
    save::Snapshot a,b;a.match=field();auto& m=a.match;
    auto id=m.addUnit(0,UnitKind::Ranger,{2,2});
    const auto crew=m.addUnit(0,UnitKind::Crew,{3,4});
    assert(m.patrol(crew,{7,2})==Result::Invalid);
    assert(m.patrol(id,{2,2})==Result::Blocked);
    assert(m.patrol(id,{14,2})==Result::Blocked);
    assert(m.patrol(id,{8,2})==Result::Ok);
    const auto enemy=m.addUnit(1,UnitKind::Crew,{6,3});
    unsigned turns=0;
    for(int t=0;t<720;++t){
        const Cell old=m.unit(id)->goal;
        m.tick();spacing(m);
        assert(m.unit(id)->order==Order::Patrol);
        if(!same(old,m.unit(id)->goal)){
            ++turns;assert(same(old,m.unit(id)->patrolOther));
        }
        if(t==119)assert(save::decode(save::encode(a),b));
        if(t>119){b.match.tick();assert(save::encode(a)==save::encode(b));}
    }
    assert(!m.unit(enemy)&&turns>=5);
    assert(m.stop(id)==Result::Ok&&m.unit(id)->order==Order::Idle);
    const auto x=m.unit(id)->x,y=m.unit(id)->y;
    for(int t=0;t<80;++t)m.tick();
    assert(m.unit(id)->x==x&&m.unit(id)->y==y);

    // Distinct group endpoints and no new unit overlap, with a civilian
    // included in the selection but not given a combat order.
    m=field();std::vector<Id> group;
    for(int y=1;y<=3;++y)group.push_back(m.addUnit(0,UnitKind::Guard,{2,y}));
    const auto worker=m.addUnit(0,UnitKind::Crew,{2,5});
    group.push_back(worker);
    assert(m.patrolGroup(group,{9,3})==Result::Ok);
    std::set<std::pair<int,int>> goals;
    for(auto g:group)if(g!=worker){
        auto* u=m.unit(g);
        assert(u->order==Order::Patrol&&goals.emplace(u->goal.x,u->goal.y).second);
    }
    assert(m.unit(worker)->order==Order::Idle);
    unsigned groupTurns=0;
    for(int t=0;t<600;++t){
        std::array<Cell,3> old{};for(unsigned i=0;i<3;++i)old[i]=m.unit(group[i])->goal;
        m.tick();spacing(m);
        for(unsigned i=0;i<3;++i){
            assert(m.unit(group[i])->order==Order::Patrol);
            if(!same(old[i],m.unit(group[i])->goal))++groupTurns;
        }
    }
    assert(groupTurns>=9);

    // A blocked destination doesn't erase the patrol. Removal lets it resume.
    m=field();id=m.addUnit(0,UnitKind::Guard,{2,2});
    assert(m.patrol(id,{8,2})==Result::Ok);
    const auto barrier=m.addBuilding(0,BuildingKind::Barrier,{8,2},true);
    for(int t=0;t<140;++t)m.tick();
    assert(m.unit(id)->order==Order::Patrol&&same(m.unit(id)->goal,{8,2}));
    assert(save::decode(save::encode(a),b)); // even while blocked
    m.hit(barrier,500);m.tick();
    for(int t=0;t<150;++t){m.tick();if(same(m.unit(id)->goal,{2,2}))break;}
    assert(same(m.unit(id)->goal,{2,2}));
    assert(m.move(id,{9,3})==Result::Ok&&m.unit(id)->order==Order::Move);

    // Reject an invalid patrol even with a correct checksum and ensure
    // decode does not replace the prior valid snapshot.
    m=field();id=m.addUnit(0,UnitKind::Guard,{2,2});
    assert(m.patrol(id,{8,2})==Result::Ok);
    const auto valid=save::encode(a);
    assert(save::decode(valid,b));
    m.unit(id)->patrolOther=m.unit(id)->goal;
    assert(!save::decode(save::encode(a),b)&&save::encode(b)==valid);
    m.unit(id)->patrolOther={14,2};
    assert(!save::decode(save::encode(a),b)&&save::encode(b)==valid);
    m.unit(id)->patrolOther={2,2};
    auto falseLegacy=save::test::v4Fixture(a);falseLegacy[4]=3;checksum(falseLegacy);
    assert(!save::decode(falseLegacy,b));

    // Non-patrol v3 layout has identical fields and retains difficulty.
    save::Snapshot old;old.match.reset(Mission::HoldRelay,Difficulty::Veteran);
    for(int t=0;t<150;++t)old.match.tick();
    const auto modern=save::encode(save::test::migrated(old));auto v3=save::test::v4Fixture(old);v3[4]=3;checksum(v3);
    assert(save::decode(v3,b)&&save::encode(b)==modern);
    // Prices shown by the HUD match the actual deductions at every level.
    for(int tier=1;tier<=3;++tier)for(unsigned index=1;index<=4;++index){
        const auto research=static_cast<Research>(index);
        Match p;p.teams[0].tier=tier;p.teams[0].stock={300,300,300,300};
        if(research==Research::Tier&&tier==3)continue;
        const auto price=p.researchCost(0,research);const auto before=p.teams[0].stock;
        assert(p.startResearch(0,research)==Result::Ok);
        assert(p.teams[0].researchRemaining==Match::researchDuration(research));
        for(unsigned i=0;i<4;++i)assert(p.teams[0].stock[i]==before[i]-price[i]);
    }
    std::cout<<"Patrol: "<<turns<<" single turns, "<<groupTurns<<" group turns; combat, save v3/v6, retry, stop and research prices passed\n";
}
