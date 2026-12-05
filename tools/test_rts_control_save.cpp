#include "rts_save.h"
#include "rts_save_test_utils.h"
#include <cassert>
#include <iostream>
using namespace aoe::rts;
using namespace aoe::rts::save;

void word(Bytes& bytes,std::size_t pos,std::uint32_t n){
    assert(pos+4<=bytes.size()-4);
    for(unsigned i=0;i<4;++i)bytes[pos+i]=std::uint8_t(n>>(8*i));
}
int main(int argc,char** argv){
    assert(argc==2);
    Snapshot s,loaded;
    auto& m=s.match;m.autoOpponent=false;
    const Id first=m.units[0].id,second=m.units[1].id,enemy=m.units[3].id;
    assert(m.unit(first)->owner==0&&m.unit(second)->owner==0&&m.unit(enemy)->owner==1);
    const Id guard=m.units[6].id;
    assert(m.unit(guard)->owner==0&&m.unit(guard)->kind==UnitKind::Guard);
    assert(s.squads.assign(m,0,0,{first,second,guard}));
    assert(s.squads.assign(m,0,1,{second,guard}));
    assert(s.squads.assign(m,0,2,{guard}));
    s.formation=Formation::Column;
    s.selection={first,guard};
    assert(m.gather(first,0)==Result::Ok);
    assert(m.patrol(guard,{10,8})==Result::Ok);
    for(int i=0;i<30;++i)m.tick();

    // Save after a casualty; stale UI IDs and duplicates never pollute the
    // serialized control state, including an enemy accidentally in a group.
    m.hit(second,1000);m.tick();
    s.squads.groups[0].insert(s.squads.groups[0].end(),{guard,enemy,999999});
    s.selection.insert(s.selection.end(),{guard,second,enemy});
    const auto bytes=encode(s);
    const auto savedUnitCount=m.units.size();
    assert(decode(bytes,loaded)&&encode(loaded)==bytes);
    assert(loaded.formation==Formation::Column);
    assert((loaded.selection==std::vector<Id>{first,guard}));
    assert((loaded.squads.recall(loaded.match,0,0)==std::vector<Id>{first,guard}));
    assert((loaded.squads.recall(loaded.match,0,1)==std::vector<Id>{guard}));
    assert((loaded.squads.recall(loaded.match,0,2)==std::vector<Id>{guard}));
    assert(loaded.selectedBuilding==0&&loaded.match.unit(guard)->order==Order::Patrol);
    for(int i=0;i<200;++i){
        s.match.tick();loaded.match.tick();assert(encode(s)==encode(loaded));
    }

    // Correct-checksum corrupt control section must not replace valid state.
    // v5 extension: mode, 3 lists (count + IDs), selection list, building ID.
    const auto start=bytes.size()-4-s.explored.size()-test::waypointTailBytes(s)-statsTailBytes-researchTailBytes-4*(savedUnitCount+1+3+1+1+2+1+1+2);
    const auto unchanged=encode(loaded);
    auto reject=[&](std::size_t pos,std::uint32_t value){
        auto bad=bytes;word(bad,pos,value);test::repairChecksum(bad);
        assert(!decode(bad,loaded)&&encode(loaded)==unchanged);
    };
    reject(start,3); // invalid formation
    reject(start+4,61); // excessive group length
    reject(start+8,enemy); // group references an enemy
    reject(start+8,second); // dead unit
    reject(start+12,first); // duplicate within one group
    reject(start+36,enemy); // selected unit is an enemy
    reject(start+44,m.core(0)); // simultaneous unit and building selection
    auto truncated=bytes;truncated.erase(truncated.begin()+start,truncated.begin()+start+4);
    test::repairChecksum(truncated);
    assert(!decode(truncated,loaded)&&encode(loaded)==unchanged);

    // A building can be selected instead of units. Both manual and automatic
    // slots independently preserve groups and formation; writing one must not
    // change the other's state or selection.
    const auto manual=std::filesystem::path(argv[1])/"manual.sav";
    const auto automatic=std::filesystem::path(argv[1])/"auto.sav";
    s.selection.clear();s.selectedBuilding=m.core(0);
    assert(write(manual,s));
    const auto manualBytes=encode(s);
    s.formation=Formation::Line;s.selection={guard};s.selectedBuilding=0;
    assert(write(automatic,s)&&read(manual,loaded)&&encode(loaded)==manualBytes);
    assert(loaded.selectedBuilding==loaded.match.core(0)&&loaded.selection.empty());
    assert(read(automatic,loaded)&&loaded.selection==s.selection&&loaded.formation==Formation::Line);
    assert(loaded.selectedBuilding==0);
    auto buildingSave=manualBytes;
    word(buildingSave,buildingSave.size()-4-s.explored.size()-test::waypointTailBytes(s)-statsTailBytes-researchTailBytes-4*s.match.units.size()-4,m.core(1));
    test::repairChecksum(buildingSave);
    assert(!decode(buildingSave,loaded)&&encode(loaded)==encode(s));

    // Old v4 snapshots can have active patrols but no selection or groups.
    auto legacy=test::v4Fixture(s);
    assert(decode(legacy,loaded)&&loaded.formation==Formation::Compact);
    assert(loaded.selection.empty()&&!loaded.selectedBuilding);
    for(auto& group:loaded.squads.groups)assert(group.empty());
    assert(loaded.match.unit(guard)->order==Order::Patrol);
    const auto expected=test::v4Fixture(loaded);
    assert(expected==legacy);

    std::cout<<"Control-state save v6: groups, live selection, formation, patrol, casualty filtering, strict corruption checks, separate slots and v4 migration passed\n";
}
