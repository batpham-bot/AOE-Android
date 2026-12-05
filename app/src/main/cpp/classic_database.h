#pragma once
#include "classic_catalog.h"
#include <array>
#include <algorithm>
#include <cmath>
#include <limits>

namespace aoe::classic_db {
// Independent, read-only metadata reader for the two classic VER 3.7
// layouts. Field order/width checked against the pinned genieutils
// DatFile, Terrain*, RandomMap, Techage*, Civ, Unit/unit/* and Research
// serializers (6c4a05ab307dd8137b08618bb8cf00596455f9ef).
// Pointers are presence flags, never file offsets. No imported game rules
// are attached to the independent RTS, and no assets are generated/exported.
enum class Section { Prefix, Terrain, MapDefinitions, Effects, Civilizations, Units, Technologies, End, Complete };
struct Report {Section section=Section::Prefix;std::size_t offset=0;bool complete()const{return section==Section::Complete;}};
struct Cost {int resource=-1,amount=0,flag=0;};
struct ClassAmount {int type=0,amount=0;};
struct Terrain {unsigned slot=0;bool enabled=false;int slp=-1,sound=-1,draw=-1;std::string name;};
struct Unit {
    unsigned slot=0,type=0;int id=-1,category=-1,hp=0;
    bool enabled=false;
    std::string name;
    float sight=0,speed=0,range=0,minRange=0,reload=0;
    int standing=-1,dying=-1,walking=-1,running=-1,attackGraphic=-1,construction=-1;
    int projectile=-1,trainAt=-1,trainTime=0,buildingTech=-1;
    std::size_t tasks=0;
    std::array<Cost,3> costs{};
    std::vector<ClassAmount> attacks,armors;
};
struct Civilization {
    unsigned slot=0,unitSlots=0;int effect=-1;
    std::string name;
    std::vector<Unit> units;
};
struct Technology {
    unsigned slot=0;
    std::string name;
    std::array<int,4> prerequisites{};
    std::array<Cost,3> costs{};
    int required=0,location=-1,time=0,effect=-1,type=0,icon=-1;
};
struct EffectCommand {unsigned type=0;int a=0,b=0,c=0;std::uint32_t valueBits=0;};
struct Effect {std::string name;std::vector<EffectCommand> commands;};
struct Database {
    std::vector<Terrain> terrains;
    std::vector<Effect> effects;
    std::vector<Civilization> civs;
    std::vector<Technology> techs;
    std::vector<int> graphicSlp;
    std::vector<bool> unitSlots,unitIds;
    unsigned mapDefinitions=0;
    std::size_t units=0,combatEntries=0,commands=0;
};

namespace detail {
struct Invalid{};
struct Reader {
    const catalog::Bytes& data;
    std::size_t pos;
    std::size_t take(std::size_t n){
        if(pos>data.size()||n>data.size()-pos)throw Invalid{};
        const auto old=pos;pos+=n;return old;
    }
    void skip(std::size_t n){take(n);}
    unsigned u8(){return data[take(1)];}
    unsigned u16(){auto p=take(2);return unsigned(data[p])|(unsigned(data[p+1])<<8);}
    std::uint32_t u32(){auto p=take(4);return std::uint32_t(data[p])|(std::uint32_t(data[p+1])<<8)|(std::uint32_t(data[p+2])<<16)|(std::uint32_t(data[p+3])<<24);}
    int i16(){const auto n=u16();return n<32768?int(n):int(n)-65536;}
    int i32(){const auto n=u32();return n<=2147483647u?int(n):int(std::int64_t(n)-4294967296ll);}
    float f32(){auto bits=u32();float v;std::memcpy(&v,&bits,4);if(!std::isfinite(v))throw Invalid{};return v;}
    unsigned count16(unsigned max){auto n=u16();if(n>max)throw Invalid{};return n;}
    unsigned count32(unsigned max){auto n=u32();if(n>max)throw Invalid{};return n;}
    std::string name(std::size_t n){
        const auto p=take(n);
        if(!n)return {};
        const char* text=reinterpret_cast<const char*>(data.data()+p);
        const auto* end=static_cast<const char*>(std::memchr(text,0,n));
        return std::string(text,end?std::size_t(end-text):n);
    }
    void array(unsigned count,std::size_t size){
        if(size&&count>(data.size()-std::min(pos,data.size()))/size)throw Invalid{};
        skip(count*size);
    }
};
inline void readTerrain(Reader& r,Database& db){
    // 32 terrain slots and 16 borders: fixed classic block is 36,304 bytes.
    const auto start=r.pos;
    r.skip(24+19*6+2);
    for(unsigned i=0;i<32;++i){
        Terrain t;t.slot=i;t.enabled=r.u8()!=0;r.skip(1);t.name=r.name(13);r.skip(13);
        t.slp=r.i32();r.skip(4);t.sound=r.i32();
        r.skip(7+23+19*6);
        t.draw=r.i16();
        r.skip(4+32*2+30*5+4);
        db.terrains.push_back(std::move(t));
    }
    // Each border has 19 groups of 12 frame descriptors.
    r.skip(16*(66+19*12*6+6)+68);
    if(r.pos-start!=36304)throw Invalid{};
}
inline void skipMapDefinitions(Reader& r,Database& db){
    // The original random-map definitions are traversed only to reach the
    // next serialized section; no generator or map creation is implemented.
    db.mapDefinitions=r.count32(4096);r.skip(4);
    r.array(db.mapDefinitions,72); // first pass: index and fixed descriptors
    constexpr std::array<unsigned,4> widths{44,24,44,24};
    for(unsigned i=0;i<db.mapDefinitions;++i){
        r.skip(36);
        for(auto width:widths){auto count=r.count32(65536);r.skip(4);r.array(count,width);}
    }
}
inline void readEffects(Reader& r,Database& db){
    const auto count=r.count32(16384);db.effects.reserve(count);
    for(unsigned i=0;i<count;++i){
        Effect effect;effect.name=r.name(31);
        const auto commands=r.count16(4096);
        if(commands>200000-db.commands)throw Invalid{};
        db.commands+=commands;
        effect.commands.reserve(commands);
        for(unsigned j=0;j<commands;++j){
            EffectCommand c;c.type=r.u8();c.a=r.i16();c.b=r.i16();c.c=r.i16();c.valueBits=r.u32();
            effect.commands.push_back(c);
        }
        db.effects.push_back(std::move(effect));
    }
}
inline Cost cost(Reader& r,bool unit){Cost c;c.resource=r.i16();c.amount=r.i16();c.flag=unit?r.i16():int(r.u8());return c;}
inline void readClassAmounts(Reader& r,Database& db,std::vector<ClassAmount>& list){
    const auto n=r.count16(256);
    if(n>200000-db.combatEntries)throw Invalid{};
    db.combatEntries+=n;list.reserve(n);
    for(unsigned j=0;j<n;++j){ClassAmount a;a.type=r.i16();a.amount=r.i16();list.push_back(a);}
}
inline Unit readUnit(Reader& r,Database& db,unsigned slot){
    Unit u;u.slot=slot;u.type=r.u8();
    switch(u.type){case 10:case 15:case 20:case 25:case 30:case 40:case 50:case 60:case 70:case 80:case 90:break;default:throw Invalid{};}
    const auto nameLength=r.count16(1024);
    u.id=r.i16();r.skip(4);u.category=r.i16();u.standing=r.i16();u.dying=r.i16();
    r.skip(3);u.hp=r.i16();u.sight=r.f32();
    // Capacity, collision dimensions, sounds, sort/icon/editor fields.
    r.skip(1+12+2+2+1+1+2+1+2);
    u.enabled=r.u8()!=0;
    // Placement/clearance, interaction, resource and UI metadata.
    r.skip(4+4+8+1+1+2+1+2+4+5+4+1);
    r.skip(12+4+2+12); // language/hotkey, flags, selection outline
    r.skip(3*7);       // resource storages (i16, float, u8)
    r.array(r.u8(),5); // damage graphics
    r.skip(6);         // selection/death sound and two legacy flags
    u.name=r.name(nameLength);r.skip(2); // copy ID
    if(u.type==90||u.type<20)return u;
    u.speed=r.f32();
    if(u.type>=30){u.walking=r.i16();u.running=r.i16();r.skip(13);}
    if(u.type>=40){
        r.skip(20);
        u.tasks=r.count16(4096);
        r.array(unsigned(u.tasks),59);
    }
    if(u.type>=50){
        r.skip(1); // base armor byte
        readClassAmounts(r,db,u.attacks);readClassAmounts(r,db,u.armors);
        r.skip(2);u.range=r.f32();r.skip(4);u.reload=r.f32();u.projectile=r.i16();
        r.skip(2+1+2+12+1);u.minRange=r.f32();u.attackGraphic=r.i16();
        r.skip(2+2+4+4);
    }
    if(u.type==60)r.skip(9);
    if(u.type>=70){
        for(auto& c:u.costs)c=cost(r,true);
        u.trainTime=r.i16();u.trainAt=r.i16();r.skip(1+2);
    }
    if(u.type==80){
        u.construction=r.i16();r.skip(1+2+1+2+2+2);
        u.buildingTech=r.i16();r.skip(2);
    }
    return u;
}
inline void readCivs(Reader& r,Database& db,Section& stage){
    const auto n=r.count16(64);if(!n)throw Invalid{};
    db.civs.reserve(n);
    db.unitSlots.resize(32768);db.unitIds.resize(32768);
    for(unsigned i=0;i<n;++i){
        stage=Section::Civilizations;
        Civilization c;c.slot=i;r.skip(1);c.name=r.name(20);
        const auto resources=r.count16(4096);c.effect=r.i16();r.array(resources,4);r.skip(1);
        c.unitSlots=r.count16(16384);
        std::vector<bool> present(c.unitSlots);
        for(unsigned k=0;k<c.unitSlots;++k)present[k]=r.u32()!=0;
        stage=Section::Units;
        const auto records=std::count(present.begin(),present.end(),true);
        if(std::size_t(records)>32768-db.units)throw Invalid{};
        c.units.reserve(std::size_t(records));
        for(unsigned k=0;k<c.unitSlots;++k)if(present[k]){
            auto u=readUnit(r,db,k);
            db.unitSlots[k]=true;
            if(u.id>=0)db.unitIds[unsigned(u.id)]=true;
            c.units.push_back(std::move(u));++db.units;
        }
        db.civs.push_back(std::move(c));
    }
}
inline void readTechs(Reader& r,Database& db){
    const auto n=r.count16(16384);db.techs.reserve(n);
    for(unsigned i=0;i<n;++i){
        Technology t;t.slot=i;
        for(auto& id:t.prerequisites)id=r.i16();
        for(auto& c:t.costs)c=cost(r,false);
        t.required=r.i16();t.location=r.i16();r.skip(4);
        t.time=r.i16();t.effect=r.i16();t.type=r.i16();t.icon=r.i16();
        r.skip(1+12);
        t.name=r.name(r.count16(1024));
        db.techs.push_back(std::move(t));
    }
}
}
inline Report parse(const catalog::Bytes& bytes,const catalog::Catalog& prefix,Database& out){
    out={};
    if(bytes.size()>32u*1024u*1024u||prefix.prefixEnd<18||prefix.prefixEnd>bytes.size()||prefix.slpByGraphic.size()>16384||std::memcmp(bytes.data(),"VER 3.7",8)!=0)return {};
    detail::Reader r{bytes,prefix.prefixEnd};Database candidate;
    Section stage=Section::Terrain;
    try{
        detail::readTerrain(r,candidate);
        stage=Section::MapDefinitions;detail::skipMapDefinitions(r,candidate);
        stage=Section::Effects;detail::readEffects(r,candidate);
        stage=Section::Civilizations;detail::readCivs(r,candidate,stage);
        stage=Section::Technologies;detail::readTechs(r,candidate);
        stage=Section::End;if(r.pos!=bytes.size())return {stage,r.pos};
    }catch(detail::Invalid){return {stage,r.pos};}
    candidate.graphicSlp=prefix.slpByGraphic;
    out=std::move(candidate);return {Section::Complete,r.pos};
}
inline bool knownSlot(const Database& db,int id){return id>=0&&std::size_t(id)<db.unitSlots.size()&&db.unitSlots[unsigned(id)];}
inline bool knownId(const Database& db,int id){return id>=0&&std::size_t(id)<db.unitIds.size()&&db.unitIds[unsigned(id)];}
inline int graphicSlp(const Database& db,int id){return id>=0&&std::size_t(id)<db.graphicSlp.size()?db.graphicSlp[unsigned(id)]:-1;}
}
