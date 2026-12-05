#include "rts_save.h"
#include "rts_audio.h"
#include <cassert>
#include <iostream>
using namespace aoe;
using namespace aoe::rts;
using namespace aoe::rts::save;
Id crew(const Match& m){for(auto& u:m.units)if(u.owner==0&&u.kind==UnitKind::Crew)return u.id;return 0;}
void repairChecksum(Bytes& b){
    auto h=checksum(b,b.size()-4);
    for(unsigned i=0;i<4;++i)b[b.size()-4+i]=std::uint8_t(h>>(8*i));
}
int main(int argc,char** argv){
    assert(argc==2);
    Snapshot a,b;
    auto& m=a.match;
    const Id worker=crew(m);
    assert(m.gather(worker,0)==Result::Ok);
    assert(m.queueUnit(0,UnitKind::Crew)==Result::Ok);
    assert(m.startResearch(0,Research::Power)==Result::Ok);
    a.explored[123]=1;a.cameraX=-170;a.cameraY=125;a.zoom=1.25f;a.sounds=false;
    assert(m.setRally(0,m.core(0),{10,6})==Result::Ok);
    for(int i=0;i<74;++i)m.tick();
    auto bytes=encode(a);
    assert(decode(bytes,b)&&encode(b)==bytes);
    for(int i=0;i<1200;++i){
        m.tick();b.match.tick();
        assert(encode(a)==encode(b));
        if(i%13==0){Snapshot temp;assert(decode(encode(a),temp));}
    }
    auto prior=encode(b);
    auto corrupt=bytes;corrupt[16]^=1;assert(!decode(corrupt,b)&&encode(b)==prior);
    corrupt=bytes;corrupt.resize(30);assert(!decode(corrupt,b)&&encode(b)==prior);
    // Correct checksum cannot make an unsupported version or invalid enum acceptable.
    corrupt=bytes;corrupt[4]=99;repairChecksum(corrupt);assert(!decode(corrupt,b));
    corrupt=bytes;corrupt[12]=10;repairChecksum(corrupt);assert(!decode(corrupt,b));
    corrupt=bytes;corrupt[corrupt.size()-5]=3;repairChecksum(corrupt);assert(!decode(corrupt,b));
    corrupt.assign(maxBytes+1,0);assert(!decode(corrupt,b));
    Snapshot invalid=a;invalid.match.units.front().owner=7;
    assert(!decode(encode(invalid),b)&&encode(b)==prior);
    const std::filesystem::path path=std::filesystem::path(argv[1])/"slot.sav";
    assert(write(path,a)&&read(path,b)&&encode(a)==encode(b));
    assert(!write(path,invalid)&&read(path,b)&&encode(a)==encode(b));
    assert(!std::filesystem::exists(path.string()+".tmp"));
    // Attack-move pauses to attack and then resumes, with no resource or order loss.
    Match battle;battle.autoOpponent=false;
    auto ranger=battle.addUnit(0,UnitKind::Ranger,{10,8});
    auto enemy=battle.addUnit(1,UnitKind::Crew,{12,7});
    assert(battle.move(crew(battle),{11,8},true)==Result::Invalid);
    assert(battle.move(ranger,{18,8},true)==Result::Ok);
    for(int i=0;i<400;++i)battle.tick();
    assert(!battle.unit(enemy)&&battle.unit(ranger)&&same(battle.cell(*battle.unit(ranger)),{18,8}));
    Snapshot battleSave;battleSave.match=battle;assert(decode(encode(battleSave),b));
    // Rally, reserved capacity, targeted production and refunds before creation.
    Match production;production.autoOpponent=false;
    auto hub=production.core(0);auto stock=production.teams[0].stock;
    assert(production.setRally(1,hub,{10,6})==Result::NoProducer);
    assert(production.setRally(0,hub,{13,2})==Result::Blocked);
    assert(production.setRally(0,hub,{10,6})==Result::Ok);
    assert(production.queueUnit(0,UnitKind::Crew,production.core(1))==Result::NoProducer);
    assert(production.queueUnit(0,UnitKind::Crew,hub)==Result::Ok);
    assert(production.cancelLast(1,hub)==Result::Invalid);
    assert(production.cancelLast(0,hub)==Result::Ok&&production.teams[0].stock==stock&&production.queued(0)==0);
    assert(production.queueUnit(0,UnitKind::Crew,hub)==Result::Ok);
    Id spawned=production.nextId;
    for(int i=0;i<250;++i)production.tick();
    assert(production.unit(spawned)&&same(production.cell(*production.unit(spawned)),{10,6}));
    assert(production.building(hub)->hasRally);
    Snapshot p;p.match=production;assert(decode(encode(p),b)&&b.match.building(hub)->hasRally);
    // Short, bounded PCM effects use a silent attack/release envelope.
    for(unsigned i=0;i<=static_cast<unsigned>(audio::Cue::Tower);++i){
        auto pcm=audio::synthesize(static_cast<audio::Cue>(i));
        assert(!pcm.empty()&&pcm.size()<=audio::rate/2&&pcm.front()==0&&pcm.back()==0);
        assert(std::any_of(pcm.begin(),pcm.end(),[](auto v){return v!=0;}));
        for(auto v:pcm)assert(std::abs(int(v))<=6000);
    }
    std::cout<<"RTS save: deterministic continuation, corrupt input, atomic slots, attack-move, rally, refunds and synthesized audio passed\n";
}
