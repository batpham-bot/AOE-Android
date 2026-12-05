#include "rts_save.h"
#include "rts_save_test_utils.h"
#include <cassert>
#include <iostream>
#include <set>
using namespace aoe;
using namespace aoe::rts;

void check(const Match& m){
    std::set<std::pair<int,int>> places;
    for(auto& b:m.buildings){assert(b.hp>0&&m.inside(b.cell)&&!m.water(b.cell));assert(places.emplace(b.cell.x,b.cell.y).second);}
    for(auto& n:m.nodes)if(n.remaining&&!n.garden){assert(m.inside(n.cell)&&!m.water(n.cell)&&n.kind<4);assert(places.emplace(n.cell.x,n.cell.y).second);}
    for(auto& u:m.units)assert(u.hp>0&&m.inside(m.cell(u))&&!m.blocked(m.cell(u)));
}
void checkSkirmishCodes(){
    Match m;
    const int columns=skirmishColumns;
    std::set<std::vector<std::uint8_t>> layouts;
    for(unsigned code=0;code<=maxMapCode;++code){
        m.reset(Mission::Skirmish,Difficulty::Standard,code);
        check(m);
        assert(m.mapCode==code&&m.teams[0].stock==m.teams[1].stock);
        std::vector<std::uint8_t> tiles(m.board().cells());
        for(int y=0;y<skirmishRows;++y)for(int x=0;x<columns;++x){
            const Cell p{x,y};
            tiles[y*columns+x]=m.blocked(p);
            assert(m.water(p)==m.water(mirrorSkirmish(p)));
        }
        for(std::size_t i=0;i<m.nodes.size();i+=2){
            const auto& a=m.nodes[i];const auto& b=m.nodes[i+1];
            assert(same(mirrorSkirmish(a.cell),b.cell)&&a.kind==b.kind&&a.remaining==b.remaining);
        }
        assert(layouts.insert(tiles).second);
        int passages=0;
        for(int y=1;y<skirmishRows;++y)
            if(m.water({columns/2,y-1})&&!m.water({columns/2,y}))++passages;
        assert(passages==2&&m.water({columns/2,0})&&m.water({columns/2,skirmishRows-1}));
        const auto start=m.cell(m.units.front());
        std::vector<Cell> frontier{start};
        tiles[start.y*columns+start.x]=2;
        for(std::size_t i=0;i<frontier.size();++i)for(auto p:Match::neighbors(frontier[i])){
            if(!m.inside(p)||tiles[p.y*columns+p.x]!=0)continue;
            tiles[p.y*columns+p.x]=2;
            frontier.push_back(p);
        }
        const auto reachable=[&](Cell p){return m.inside(p)&&tiles[p.y*columns+p.x]==2;};
        for(const auto& node:m.nodes){
            const auto sides=Match::neighbors(node.cell);
            assert(std::any_of(sides.begin(),sides.end(),reachable));
        }
        for(const auto& unit:m.units)assert(reachable(m.cell(unit)));
    }
}
void saveSkirmish(){
    save::Snapshot current,copy;
    auto& m=current.match;
    m.reset(Mission::Skirmish,Difficulty::Veteran,731);
    m.autoOpponent=false;
    current.explored.assign(m.board().cells(),0);
    auto sameCode=current;
    sameCode.match.reset(m.mission,m.difficulty,m.mapCode);sameCode.match.autoOpponent=false;
    assert(save::encode(sameCode)==save::encode(current));
    const auto id=m.units.front().id;
    assert(m.move(id,{31,16})==Result::Ok&&m.move(id,{32,17},false,true)==Result::Ok);
    for(int i=0;i<145;++i)m.tick();
    const auto encoded=save::encode(current);
    assert(encoded[4]==13&&save::decode(encoded,copy)&&copy.match.mapCode==731);
    auto bad=encoded;
    bad.at(16)=255;bad.at(17)=255;save::test::repairChecksum(bad);
    assert(!save::decode(bad,copy)&&save::encode(copy)==encoded);
    bad=encoded;
    bad.at(4)=12;save::test::repairChecksum(bad);
    assert(!save::decode(bad,copy)&&save::encode(copy)==encoded);
    for(int i=0;i<300;++i){m.tick();copy.match.tick();}
    assert(save::encode(current)==save::encode(copy)&&same(m.cell(*m.unit(id)),{32,17}));
    m.reset(Mission::Outpost);current.explored.assign(m.board().cells(),0);
    assert(save::encode(current)[4]==12&&m.mapCode==defaultMapCode);
}
int main(){
    checkSkirmishCodes();saveSkirmish();
    for(unsigned index=0;index<missionCount;++index){
        auto mission=static_cast<Mission>(index);
        Match m;m.reset(mission);check(m);
        assert(m.result==0&&m.core(0)&&m.core(1));
        assert(m.population(0)<=m.capacity(0)&&m.population(1)<=m.capacity(1));
        for(auto& u:m.units)if(u.owner==0&&u.kind==UnitKind::Crew){
            assert(!m.path(u,m.building(m.core(1))->cell,true).empty());
            for(std::size_t n=0;n<m.nodes.size();++n)assert(!m.path(u,m.nodes[n].cell,true).empty());
        }
        save::Snapshot a,b;a.match=m;a.explored.assign(m.board().cells(),0);
        assert(save::decode(save::encode(a),b)&&b.match.mission==mission);
        for(int t=0;t<3200&&!a.match.result;++t){
            a.match.tick();b.match.tick();
            if(t%100==0){check(a.match);save::Snapshot c;assert(save::decode(save::encode(a),c));assert(save::encode(a)==save::encode(b));}
        }
        assert(save::decode(save::encode(a),b));
        std::cout<<missionName(mission)<<": AI simulated "<<a.match.elapsed<<" ticks, outcome "<<a.match.result<<"\n";
    }
    // Economic objective via real worker construction and cargo deliveries.
    Match supply;supply.reset(Mission::SupplyCrossing);
    std::vector<Id> crew;
    for(auto& u:supply.units)if(u.owner==0&&u.kind==UnitKind::Crew)crew.push_back(u.id);
    assert(supply.construct(crew[0],BuildingKind::Depot,{5,5})==Result::Ok);
    assert(supply.construct(crew[1],BuildingKind::Depot,{5,10})==Result::Ok);
    for(int i=0;i<250;++i)supply.tick();
    assert(supply.completeDepots()==2&&supply.result==0);
    for(auto id:crew)assert(supply.gather(id,2)==Result::Ok);
    for(int i=0;i<5000&&!supply.result;++i)supply.tick();
    assert(supply.result==1&&supply.core(1)&&supply.teams[0].stock[3]>=supplyGoal);
    save::Snapshot won;won.match=supply;save::Snapshot restored;
    assert(save::decode(save::encode(won),restored)&&restored.match.result==1);
    // Relay precise timer and core survival take precedence over the clock.
    Match relay;relay.reset(Mission::HoldRelay);relay.autoOpponent=false;
    for(int i=0;i<relaySeconds*hz-1;++i)relay.tick();
    assert(!relay.result);relay.tick();assert(relay.result==1&&relay.core(1));
    relay.reset(Mission::HoldRelay);relay.elapsed=relaySeconds*hz-1;relay.hit(relay.core(0),1000);relay.tick();
    assert(relay.result==-1);
    // Win Relay against the actual AI by mining stone, building towers,
    // repairing the core as needed and queueing additional defenders.
    Match defended;defended.reset(Mission::HoldRelay);
    std::vector<Id> workers;
    for(auto& u:defended.units)if(u.owner==0&&u.kind==UnitKind::Crew)workers.push_back(u.id);
    assert(defended.construct(workers[0],BuildingKind::Tower,{8,8})==Result::Ok);
    assert(defended.gather(workers[1],4)==Result::Ok);
    assert(defended.gather(workers[2],2)==Result::Ok);
    for(int i=0;i<3500&&!defended.result;++i){
        defended.tick();if(i%20)continue;
        if(auto* u=defended.unit(workers[0]);u&&u->order==Order::Idle){
            bool built=false;
            for(auto p:std::array<Cell,4>{{{7,6},{7,9},{6,6},{8,10}}})
                if(!defended.buildingAt(p)&&defended.construct(workers[0],BuildingKind::Tower,p)==Result::Ok){built=true;break;}
            if(!built)defended.gather(workers[0],0);
        }
        if(i%100==0){
            if(auto* hub=defended.building(defended.core(0));hub&&hub->hp<300&&defended.unit(workers[2]))
                defended.workAt(workers[2],hub->id);
            else if(auto* worker=defended.unit(workers[2]);worker&&worker->order==Order::Idle)
                defended.gather(worker->id,2);
            defended.queueUnit(0,UnitKind::Ranger);
        }
    }
    assert(defended.result==1&&defended.elapsed==relaySeconds*hz);
    // Published v1 has no mission, difficulty or v5 control-state extension. Decode to standard Outpost.
    save::Snapshot legacy;legacy.match.gather(legacy.match.units[0].id,0);
    for(int i=0;i<43;++i)legacy.match.tick();
    legacy.sounds=false;legacy.explored[12]=1;
    const auto modern=save::encode(save::test::migrated(legacy));auto old=save::test::v4Fixture(legacy);
    old.erase(old.begin()+8,old.begin()+16);old[4]=1;
    const auto hash=save::checksum(old,old.size()-4);
    for(unsigned i=0;i<4;++i)old[old.size()-4+i]=std::uint8_t(hash>>(8*i));
    assert(save::decode(old,restored)&&save::encode(restored)==modern);
    auto bad=modern;bad[8]=99;const auto badHash=save::checksum(bad,bad.size()-4);
    for(unsigned i=0;i<4;++i)bad[bad.size()-4+i]=std::uint8_t(badHash>>(8*i));
    assert(!save::decode(bad,restored));
    std::cout<<"1,000 skirmish layouts, mission connectivity, save migration, economic and timed objectives passed\n";
}
