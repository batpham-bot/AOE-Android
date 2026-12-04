#include "rts_save.h"
#include "rts_save_test_utils.h"
#include <cassert>
#include <iostream>
using namespace aoe::rts;

void checksum(save::Bytes& bytes){
    auto h=save::checksum(bytes,bytes.size()-4);
    for(unsigned i=0;i<4;++i)bytes[bytes.size()-4+i]=std::uint8_t(h>>(8*i));
}
int attackers(const Match& m){
    return int(std::count_if(m.units.begin(),m.units.end(),[](const Unit& u){
        return u.owner==1&&u.hp>0&&u.kind!=UnitKind::Crew&&u.order==Order::Attack;
    }));
}
int main(){
    // Same fixed board, starting stocks, rules and units at every difficulty.
    // Confirm AI opening time, limited easy raids and save determinism on
    // all fifteen playable combinations, not just an isolated AI invocation.
    for(unsigned i=0;i<missionCount;++i){
        const auto mission=static_cast<Mission>(i);
        save::Snapshot initial;initial.match.reset(mission);initial.explored.assign(initial.match.board().cells(),0);
        for(unsigned j=0;j<difficultyCount;++j){
            const auto level=static_cast<Difficulty>(j);
            save::Snapshot a,b;auto& m=a.match;m.reset(mission,level);a.explored.assign(m.board().cells(),0);
            auto identical=a;identical.match.difficulty=Difficulty::Standard;
            assert(save::encode(identical)==save::encode(initial));
            int first=-1,peak=0;
            for(int t=0;t<3200&&!m.result;++t){
                m.tick();
                const int n=attackers(m);peak=std::max(peak,n);
                if(n&&first<0)first=int(m.elapsed);
                if(m.elapsed<raidSeconds(mission,level)*hz)assert(n==0);
                if(level==Difficulty::Relaxed)assert(n<=2);
                if(t==401)assert(save::decode(save::encode(a),b));
                if(t>401){b.match.tick();if(t%100==0)assert(save::encode(a)==save::encode(b));}
            }
            assert(first==int(raidSeconds(mission,level)*hz));
            assert(save::decode(save::encode(a),b)&&b.match.difficulty==level);
            if(level==Difficulty::Veteran&&mission!=Mission::HoldRelay)assert(m.teams[1].tier>=2);
            std::cout<<missionName(mission)<<" "<<difficultyName(level)<<": first raid "<<first/hz
                     <<"s, peak "<<peak<<" raiders, tier "<<m.teams[1].tier<<"\n";
        }
    }

    // Advanced orders spend ordinary stocks; repairing structures uses the
    // same worker path, action and timber cost as player repairs.
    Match repair;repair.reset(Mission::Outpost,Difficulty::Veteran);
    const auto hub=repair.core(1);repair.hit(hub,240);repair.elapsed=hz;
    repair.aiTick();
    assert(repair.assignedTo(hub,Order::Repair));
    const int timber=repair.teams[1].stock[0],hp=repair.building(hub)->hp;
    repair.autoOpponent=false;
    for(int t=0;t<100;++t)repair.tick();
    assert(repair.building(hub)->hp>hp);
    assert(repair.teams[1].stock[0]==timber-(repair.building(hub)->hp-hp)/8);

    Match tech;tech.reset(Mission::Outpost,Difficulty::Veteran);
    tech.elapsed=40*hz;tech.teams[1].stock={0,0,0,0};tech.veteranResearch();
    assert(tech.teams[1].research==Research::None&&tech.teams[1].tier==1);
    tech.teams[1].stock={30,15,10,45};tech.veteranResearch();
    assert((tech.teams[1].stock==Stock{0,0,0,0})&&tech.teams[1].research==Research::Tier);
    tech.autoOpponent=false;
    for(int t=0;t<240;++t)tech.tick();
    assert(tech.teams[1].tier==2&&tech.teams[1].research==Research::None);

    // Guard the home base proactively even before the normal first raid.
    Match defense;defense.reset(Mission::Outpost,Difficulty::Veteran);
    const Id intruder=defense.addUnit(0,UnitKind::Guard,{21,9});
    defense.elapsed=hz;defense.aiTick();
    assert(defense.assignedTo(intruder,Order::Attack));

    // Veteran can use the paid advanced workshop, tower and vehicles.
    Match advanced;advanced.reset(Mission::Outpost,Difficulty::Veteran);
    advanced.addBuilding(1,BuildingKind::Yard,{24,8},true);
    advanced.addBuilding(1,BuildingKind::Habitat,{27,10},true);
    advanced.addBuilding(1,BuildingKind::Depot,{22,7},true);
    advanced.teams[1].tier=2;advanced.teams[1].stock={200,100,100,200};
    for(int t=0;t<720;++t)advanced.tick();
    assert(advanced.hasBuilding(1,BuildingKind::MachineShop)&&advanced.hasBuilding(1,BuildingKind::Tower));
    assert(std::any_of(advanced.buildings.begin(),advanced.buildings.end(),[](const Building& b){
        return b.owner==1&&b.kind==BuildingKind::MachineShop&&b.complete();
    }));
    assert(std::any_of(advanced.units.begin(),advanced.units.end(),[](const Unit& u){
        return u.owner==1&&u.kind==UnitKind::Rover;
    })||std::any_of(advanced.buildings.begin(),advanced.buildings.end(),[](const Building& b){
        return b.owner==1&&std::find(b.queue.begin(),b.queue.end(),UnitKind::Rover)!=b.queue.end();
    }));

    // Published v2 had a mission but no difficulty; old games stay Standard.
    save::Snapshot old,b;old.match.reset(Mission::SupplyCrossing);
    for(int t=0;t<43;++t)old.match.tick();
    const auto modern=save::encode(save::test::migrated(old));
    auto v2=save::test::v4Fixture(old);v2.erase(v2.begin()+12,v2.begin()+16);v2[4]=2;checksum(v2);
    assert(save::decode(v2,b)&&save::encode(b)==modern);
    auto bad=modern;bad[12]=99;checksum(bad);
    assert(!save::decode(bad,b)&&save::encode(b)==modern);
    std::cout<<"AI difficulty, paid advanced actions, save v2 migration passed\n";
}
