#include "classic_database.h"
#include "classic_map_audit.h"
#include "dat_ui.h"
#include <cassert>
#include <iostream>

using namespace aoe;
struct Writer {
    catalog::Bytes bytes;
    void u8(unsigned v){bytes.push_back(std::uint8_t(v));}
    void u16(int v){u8(unsigned(v));u8(unsigned(v)>>8);}
    void u32(std::uint32_t v){for(int i=0;i<4;++i)u8(v>>(8*i));}
    void f(float v){std::uint32_t bits;std::memcpy(&bits,&v,4);u32(bits);}
    void zeros(std::size_t n){bytes.resize(bytes.size()+n);}
    void name(const std::string& s,std::size_t n){assert(s.size()<=n);bytes.insert(bytes.end(),s.begin(),s.end());zeros(n-s.size());}
};
int main(){
    Writer w;
    w.name("VER 3.7",8);
    for(int i=0;i<5;++i)w.u16(0);
    const auto prefixEnd=w.bytes.size();
    w.zeros(140);
    for(int i=0;i<32;++i){
        w.u8(i==2);w.u8(0);w.name("Synthetic",13);w.zeros(13);
        w.u32(i==2?9876u:0xffffffffu);w.zeros(4);w.u32(42);w.zeros(144);w.u16(-1);w.zeros(222);
    }
    w.zeros(16*1440+68);
    const auto mapStart=w.bytes.size();
    assert(mapStart-prefixEnd==36304);
    w.u32(1);w.u32(0);w.zeros(72+36);
    for(int width:{44,24,44,24}){w.u32(1);w.u32(0);w.zeros(width);}
    const auto effectsStart=w.bytes.size();
    w.u32(1);w.name("Synthetic effect",31);w.u16(1);w.u8(9);w.u16(-2);w.u16(3);w.u16(4);w.u32(0x7fc00001u);
    const auto civStart=w.bytes.size();
    w.u16(1);w.u8(1);w.name("Synthetic group",20);w.u16(1);w.u16(0);w.f(23);w.u8(0);
    w.u16(4);for(int pointer:{0,1,0,3})w.u32(pointer);
    const auto unitStart=w.bytes.size();
    auto common=[&](int type,int id){
        w.u8(type);w.u16(5);w.u16(id);w.zeros(4);w.u16(8);w.u16(0);w.u16(-1);w.zeros(3);
        w.u16(123);const auto sight=w.bytes.size();w.f(6.5f);w.zeros(24);w.u8(1);
        w.zeros(37+30+21);w.u8(1);w.zeros(5+6);w.name("dummy",5);w.u16(id);
        return sight;
    };
    common(10,19);
    const auto secondUnit=w.bytes.size();
    const auto sight=common(80,20);
    w.f(2.5);w.u16(2);w.u16(-1);w.zeros(13);
    w.zeros(20);w.u16(1);w.zeros(59);
    w.u8(0);w.u16(2);w.u16(3);w.u16(7);w.u16(4);w.u16(-2);
    w.u16(1);w.u16(3);w.u16(9);
    w.zeros(2);w.f(8);w.zeros(4);w.f(1.25);w.u16(12);
    w.zeros(18);w.f(2);w.u16(7);w.zeros(12);
    w.u16(5);w.u16(60);w.u16(1);w.zeros(12);w.u16(22);w.u16(1);w.zeros(3);
    w.u16(9);w.zeros(10);w.u16(2);w.zeros(2);
    const auto techStart=w.bytes.size();
    w.u16(1);for(int id:{1,2,-1,-1})w.u16(id);
    w.u16(7);w.u16(60);w.u8(1);w.zeros(10);
    w.u16(2);w.u16(1);w.zeros(4);w.u16(30);w.u16(0);w.u16(4);w.u16(5);w.zeros(13);
    w.u16(4);w.name("test",4);
    catalog::Catalog prefix;
    assert(catalog::parse(w.bytes,prefix)&&prefix.prefixEnd==prefixEnd);
    prefix.slpByGraphic={9876,-1,666};
    classic_db::Database db;
    auto report=classic_db::parse(w.bytes,prefix,db);
    assert(report.complete()&&report.offset==w.bytes.size());
    assert(db.terrains.size()==32&&db.terrains[2].enabled&&db.terrains[2].slp==9876&&db.terrains[2].sound==42&&db.terrains[2].draw==-1);
    assert(db.mapDefinitions==1&&db.effects.size()==1&&db.commands==1&&db.effects[0].commands[0].a==-2&&db.effects[0].commands[0].valueBits==0x7fc00001u);
    assert(db.civs.size()==1&&db.units==2&&db.civs[0].units.size()==2&&db.combatEntries==3);
    const auto& u=db.civs[0].units[1];assert(u.slot==3&&u.id==20&&u.hp==123&&u.enabled&&u.sight==6.5&&u.speed==2.5&&u.walking==2&&u.tasks==1);
    assert(u.range==8&&u.minRange==2&&u.reload==1.25&&u.projectile==12&&u.attackGraphic==7);
    assert(u.costs[0].resource==5&&u.costs[0].amount==60&&u.costs[0].flag==1&&u.trainTime==22&&u.trainAt==1&&u.construction==9&&u.buildingTech==2);
    assert(u.attacks.size()==2&&u.attacks[1].amount==-2&&u.armors.size()==1&&u.armors[0].amount==9);
    const auto& t=db.techs.at(0);assert(t.prerequisites[1]==2&&t.prerequisites[2]==-1&&t.costs[0].amount==60&&t.required==2&&t.location==1&&t.time==30&&t.effect==0&&t.icon==5&&t.name=="test");
    assert(classic_db::graphicSlp(db,0)==9876&&classic_db::graphicSlp(db,2)==666&&classic_db::graphicSlp(db,-1)==-1&&classic_db::graphicSlp(db,99)==-1);
    scenario::Map map;map.tiles={2,0,0,1,0,0,99,0,0};map.objects.resize(5);map.objectsValid=true;
    map.objects[0].type=1;map.objects[1].type=3;map.objects[2].type=20;map.objects[3].type=99;map.objects[4].type=20;
    auto coverage=classic_map_audit::compare(map,db);
    assert(coverage.tiles==3&&coverage.terrainSlots==2&&coverage.terrainEnabled==1&&coverage.objects==5&&coverage.slots==2&&coverage.recordIds==2&&coverage.types.size()==4);
    assert(coverage.types[0].slot&&!coverage.types[0].recordId&&coverage.types[2].recordId&&!coverage.types[2].slot);
    map.objectsValid=false;coverage=classic_map_audit::compare(map,db);assert(!coverage.objectsValid&&coverage.types.empty()&&coverage.objects==0);
    const auto good=w.bytes;
    auto rejects=[&](catalog::Bytes bad,classic_db::Section section){
        const auto result=classic_db::parse(bad,prefix,db);
        assert(!result.complete()&&result.section==section&&db.civs.empty()&&db.terrains.empty()&&db.effects.empty());
    };
    using S=classic_db::Section;
    const std::array<std::pair<std::size_t,S>,6> cuts{{{prefixEnd+1,S::Terrain},{mapStart+1,S::MapDefinitions},{effectsStart+1,S::Effects},{civStart+1,S::Civilizations},{unitStart+1,S::Units},{techStart+1,S::Technologies}}};
    for(const auto& cut:cuts){auto bad=good;bad.resize(cut.first);rejects(bad,cut.second);}
    auto bad=good;bad.push_back(0);rejects(bad,S::End);
    bad=good;bad[secondUnit]=255;rejects(bad,S::Units);
    bad=good;bad[sight]=bad[sight+1]=0;bad[sight+2]=128;bad[sight+3]=127;rejects(bad,S::Units);
    bad=good;bad[mapStart]=bad[mapStart+1]=255;rejects(bad,S::MapDefinitions);
    bad=good;bad[unitStart+1]=bad[unitStart+2]=255;rejects(bad,S::Units);
    bad=good;bad[effectsStart]=bad[effectsStart+1]=255;rejects(bad,S::Effects);
    bad=good;bad[0]='X';rejects(bad,S::Prefix);
    dat_ui::State state;state.select(dat_ui::Tab::Units);state.page=2;state.detail=7;state.group(3);
    assert(state.civ==3&&state.page==0&&state.detail==audit_ui::noIndex);
    assert(dat_ui::pages(13,6)==3&&dat_ui::pages(0,7)==1);
    assert(dat_ui::unitRow(5).y+dat_ui::unitRow(5).h< audit_ui::prev.y);
    assert(dat_ui::coverageRow(4).y+dat_ui::coverageRow(4).h< audit_ui::prev.y);
    std::cout<<"Classic database metadata, truncation and map coverage checks passed\n";
}
