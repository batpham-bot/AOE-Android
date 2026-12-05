#pragma once
#include "rts_match.h"
#include "rts_groups.h"
#include "rts_formation.h"
#include <cstring>
#include <filesystem>
#include <fstream>
#include <set>
#include <system_error>

namespace aoe::rts::save {
// Explicit versioned little-endian state, independent of struct layout and ABI.
inline constexpr std::size_t maxBytes=1024*1024;
inline constexpr std::uint32_t magic=0x5354524f,version=16;
using Bytes=std::vector<std::uint8_t>;
// v7 tail: three waiting slots per team, padded with None. Fixed size
// permits old layouts to be tested and migrated without offset guessing.
inline constexpr std::size_t researchTailBytes=2*(researchJobLimit-1)*4;
// v11 keeps speed, coverage start tick and two fixed sets of 64-bit counters.
inline constexpr std::size_t statsTailBytes=4+8+2*statCount*8;
struct Snapshot {
    Match match;
    std::vector<std::uint8_t> explored=std::vector<std::uint8_t>(width*height);
    int cameraX=0,cameraY=0;
    float zoom=1;
    bool sounds=true;
    Speed speed=Speed::Normal;
    ControlGroups squads;
    Formation formation=Formation::Compact;
    std::vector<Id> selection;
    Id selectedBuilding=0;
};
inline std::uint32_t checksum(const Bytes& bytes,std::size_t n){
    std::uint32_t h=2166136261u;
    for(std::size_t i=0;i<n;++i){h^=bytes[i];h*=16777619u;}
    return h;
}
struct Writer{
    Bytes bytes;
    void number(std::uint32_t n){for(unsigned i=0;i<4;++i)bytes.push_back(std::uint8_t(n>>(8*i)));}
    void wide(std::uint64_t n){number(std::uint32_t(n));number(std::uint32_t(n>>32));}
    void integer(int n){number(static_cast<std::uint32_t>(n));}
    void real(float f){static_assert(sizeof(float)==4);std::uint32_t n;std::memcpy(&n,&f,4);number(n);}
    void cell(Cell c){integer(c.x);integer(c.y);}
    template<class E>void enumeration(E e){number(static_cast<std::uint32_t>(e));}
};
struct Reader{
    const Bytes& bytes;std::size_t end,pos=0;bool ok=true;BoardSize board{};
    std::uint32_t number(){
        if(!ok||pos>end||end-pos<4){ok=false;return 0;}
        std::uint32_t n=0;for(unsigned i=0;i<4;++i)n|=std::uint32_t(bytes[pos++])<<(8*i);return n;
    }
    std::uint64_t wide(){const auto lo=number(),hi=number();return std::uint64_t(lo)|(std::uint64_t(hi)<<32);}
    int integer(){
        auto n=number();
        // Avoid implementation-defined unsigned to signed conversions.
        return n<=0x7fffffffu?static_cast<int>(n):static_cast<int>(-1-static_cast<std::int64_t>(0xffffffffu-n));
    }
    int range(int low,int high){int n=integer();if(n<low||n>high)ok=false;return ok?n:low;}
    unsigned count(unsigned max){auto n=number();if(n>max)ok=false;return ok?n:0;}
    float real(float low,float high){
        auto n=number();float f;std::memcpy(&f,&n,4);
        if(!std::isfinite(f)||f<low||f>high)ok=false;
        return ok?f:low;
    }
    Cell cell(){return {range(0,board.columns-1),range(0,board.rows-1)};}
    template<class E>E enumeration(unsigned max){return static_cast<E>(count(max));}
};
// Selection and control groups may reference recent casualties in the live UI.
// Canonicalize them on write, but reject malformed references on read.
inline void writeOwnedIds(Writer& w,const Match& m,const std::vector<Id>& ids){
    auto live=ControlGroups::live(m,0,ids);
    w.number(static_cast<std::uint32_t>(live.size()));
    for(auto id:live)w.number(id);
}
inline bool readOwnedIds(Reader& r,const Match& m,std::vector<Id>& ids){
    const auto n=r.count(60);
    for(unsigned i=0;i<n&&r.ok;++i){
        const auto id=r.number();
        const auto* u=m.unit(id);
        if(!r.ok||!u||u->owner!=0||std::find(ids.begin(),ids.end(),id)!=ids.end())return false;
        ids.push_back(id);
    }
    return r.ok;
}
inline Bytes encode(const Snapshot& s){
    Writer w;const auto& m=s.match;
    const bool skirmish=m.mission==Mission::Skirmish;
    const bool resourceRallies=std::any_of(m.buildings.begin(),m.buildings.end(),[](const Building& b){
        return b.rallyNode!=-1;
    });
    const bool escortOrders=std::any_of(m.units.begin(),m.units.end(),[](const Unit& u){
        return u.order==Order::Escort;
    });
    const bool trackedAttacks=std::any_of(m.units.begin(),m.units.end(),[](const Unit& u){
        return u.lastSeenTarget.has_value();
    });
    const auto fileVersion=trackedAttacks?version:escortOrders?15u:resourceRallies?14u:skirmish?13u:12u;
    w.number(magic);w.number(fileVersion);
    w.enumeration(m.mission);w.enumeration(m.difficulty);
    if(skirmish)w.number(m.mapCode);
    w.number(std::uint32_t(m.elapsed));w.number(std::uint32_t(m.elapsed>>32));
    w.integer(m.result);w.number(m.autoOpponent);w.number(m.nextId);
    for(auto& t:m.teams){
        for(auto n:t.stock)w.integer(n);
        w.integer(t.tier);w.integer(t.power);w.integer(t.armor);w.integer(t.logistics);
        w.enumeration(t.research);w.integer(t.researchRemaining);
    }
    w.number(m.units.size());
    for(auto& u:m.units){
        w.number(u.id);w.integer(u.owner);w.enumeration(u.kind);w.integer(u.hp);
        w.real(u.x);w.real(u.y);w.enumeration(u.order);w.number(u.target);
        if(fileVersion>=16){
            w.number(u.lastSeenTarget.has_value());
            if(u.lastSeenTarget)w.cell(*u.lastSeenTarget);
        }
        w.integer(u.node);w.integer(u.resumeNode);w.integer(u.cargo);w.integer(u.cargoKind);
        w.integer(u.cooldown);w.integer(u.work);w.integer(u.retry);w.integer(u.flash);
        w.cell(u.goal);if(u.order==Order::Patrol)w.cell(u.patrolOther);w.number(u.next);w.number(u.route.size());
        for(auto c:u.route)w.cell(c);
    }
    w.number(m.buildings.size());
    for(auto& b:m.buildings){
        w.number(b.id);w.integer(b.owner);w.enumeration(b.kind);w.cell(b.cell);
        w.integer(b.hp);w.integer(b.work);w.integer(b.cooldown);w.integer(b.trainRemaining);
        w.number(b.queue.size());for(auto k:b.queue)w.enumeration(k);
        w.number(b.hasRally);w.cell(b.rally);
        if(fileVersion>=14)w.integer(b.rallyNode);
    }
    w.number(m.nodes.size());
    for(auto& n:m.nodes){w.cell(n.cell);w.number(n.kind);w.integer(n.remaining);w.number(n.garden);}
    w.integer(s.cameraX);w.integer(s.cameraY);w.real(s.zoom);w.number(s.sounds);
    w.enumeration(s.formation);
    for(const auto& group:s.squads.groups)writeOwnedIds(w,m,group);
    const auto chosen=ControlGroups::live(m,0,s.selection);
    w.number(static_cast<std::uint32_t>(chosen.size()));
    for(auto id:chosen)w.number(id);
    const auto* b=m.building(s.selectedBuilding);
    w.number(chosen.empty()&&b&&b->owner==0?b->id:0);
    // v6 adds one bounded stance word per unit in serialized unit order.
    for(const auto& u:m.units)w.enumeration(u.stance);
    for(const auto& t:m.teams)for(std::size_t i=0;i<researchJobLimit-1;++i)
        w.enumeration(i<t.researchQueue.size()?t.researchQueue[i]:Research::None);
    if(m.mission==Mission::SignalNetwork)w.number(m.signalTicks);
    w.enumeration(s.speed);w.wide(m.statsSince);
    for(const auto& t:m.teams)for(auto value:t.stats.values)w.wide(value);
    for(const auto& u:m.units){
        w.number(u.waypoints.size());
        for(const auto& waypoint:u.waypoints){w.cell(waypoint.goal);w.number(waypoint.engage);}
    }
    // Do not silently discard explored cells if a caller supplies fog from
    // another board. write() validates before replacing an existing save.
    if(s.explored.size()!=std::size_t(m.board().cells()))return {};
    for(auto v:s.explored)w.bytes.push_back(v);
    w.number(checksum(w.bytes,w.bytes.size()));return w.bytes;
}
inline bool decode(const Bytes& bytes,Snapshot& out){
    if(bytes.size()<16||bytes.size()>maxBytes)return false;
    Reader tail{bytes,bytes.size(),bytes.size()-4};
    if(tail.number()!=checksum(bytes,bytes.size()-4))return false;
    Reader r{bytes,bytes.size()-4};
    if(r.number()!=magic)return false;
    const auto fileVersion=r.number();if(fileVersion<1||fileVersion>version)return false;
    Snapshot s;auto& m=s.match;
    // Build 230 saves had no mission field and always used Outpost.
    if(fileVersion>=2)m.mission=r.enumeration<Mission>(fileVersion>=13?missionCount-1:
        fileVersion>=10?campaignMissionCount-1:fileVersion>=8?3:2);
    if(fileVersion>=3)m.difficulty=r.enumeration<Difficulty>(difficultyCount-1);
    if(m.mission==Mission::Skirmish)m.mapCode=r.count(maxMapCode);
    r.board=m.board();
    const int width=r.board.columns,height=r.board.rows;
    s.explored.assign(std::size_t(r.board.cells()),0);
    m.units.clear();m.buildings.clear();m.nodes.clear();
    auto lo=r.number(),hi=r.number();m.elapsed=std::uint64_t(lo)|(std::uint64_t(hi)<<32);
    m.result=r.range(-1,1);m.autoOpponent=r.count(1);m.nextId=r.number();
    if(!m.nextId||m.nextId>10000000||m.elapsed>1000000000ull)return false;
    for(auto& t:m.teams){
        for(auto& n:t.stock)n=r.range(0,10000000);
        t.tier=r.range(1,3);t.power=r.range(0,t.tier);t.armor=r.range(0,t.tier);t.logistics=r.range(0,t.tier);
        t.research=r.enumeration<Research>(4);t.researchRemaining=r.range(0,240);
        if((t.research==Research::None)!=(t.researchRemaining==0))return false;
        if(t.research==Research::Tier&&t.tier==3)return false;
        if((t.research==Research::Power&&t.power>=t.tier)||(t.research==Research::Armor&&t.armor>=t.tier)||
           (t.research==Research::Logistics&&t.logistics>=t.tier))return false;
    }
    std::set<Id> ids;std::set<int> footprints;
    auto validId=[&](Id id){return id&&id<m.nextId&&ids.insert(id).second;};
    const auto units=r.count(120);
    for(unsigned i=0;i<units&&r.ok;++i){
        Unit u;u.id=r.number();u.owner=r.range(0,1);u.kind=r.enumeration<UnitKind>(4);
        u.hp=r.range(1,spec(u.kind).hp);u.x=r.real(0,width-1);u.y=r.real(0,height-1);
        u.order=r.enumeration<Order>(fileVersion>=15?static_cast<unsigned>(Order::Escort):fileVersion>=4?8:7);u.target=r.number();
        if(fileVersion>=16&&r.count(1)){
            u.lastSeenTarget=r.cell();
            if(u.order!=Order::Attack||m.water(*u.lastSeenTarget))return false;
        }
        u.node=r.range(-1,511);u.resumeNode=r.range(-1,511);u.cargo=r.range(0,8);u.cargoKind=r.range(-1,3);
        u.cooldown=r.range(0,40);u.work=r.range(0,hz);u.retry=r.range(0,10);u.flash=r.range(0,6);
        u.goal=r.cell();if(u.order==Order::Patrol){u.patrolOther=r.cell();if(m.water(u.goal)||m.water(u.patrolOther)||same(u.goal,u.patrolOther))return false;}u.next=r.count(width*height);const auto routes=r.count(width*height);
        if(!validId(u.id)||u.target>=m.nextId||u.next>routes||m.water(m.cell(u)))return false;
        if((u.cargo==0)!=(u.cargoKind==-1)||(u.kind!=UnitKind::Crew&&u.cargo))return false;
        if(u.kind!=UnitKind::Crew&&(u.order==Order::Gather||u.order==Order::Deliver||u.order==Order::Build||u.order==Order::Repair))return false;
        if(u.kind==UnitKind::Crew&&(u.order==Order::Attack||u.order==Order::AttackMove||u.order==Order::Patrol||u.order==Order::Escort))return false;
        for(unsigned j=0;j<routes&&r.ok;++j){
            Cell c=r.cell();if(m.water(c))return false;
            if(j&&std::abs(c.x-u.route.back().x)+std::abs(c.y-u.route.back().y)!=1)return false;
            u.route.push_back(c);
        }
        m.units.push_back(std::move(u));
    }
    const auto buildings=r.count(160);std::array<int,2> cores{};
    for(unsigned i=0;i<buildings&&r.ok;++i){
        Building b;b.id=r.number();b.owner=r.range(0,1);b.kind=r.enumeration<BuildingKind>(fileVersion>=9?static_cast<unsigned>(buildingSpecs.size()-1):7);b.cell=r.cell();
        b.hp=r.range(1,spec(b.kind).hp);b.work=r.range(0,spec(b.kind).work);
        b.cooldown=r.range(0,b.kind==BuildingKind::Exchange?Match::tradeCooldown:b.kind==BuildingKind::Clinic?Match::clinicCooldown:24);b.trainRemaining=r.range(0,230);
        const auto queued=r.count(3);
        if((b.kind==BuildingKind::Exchange||b.kind==BuildingKind::Clinic)&&!b.complete()&&b.cooldown)return false;
        if(!validId(b.id)||m.water(b.cell)||!footprints.insert(b.cell.y*width+b.cell.x).second)return false;
        if(b.kind==BuildingKind::Core&&++cores[b.owner]>1)return false;
        for(unsigned j=0;j<queued&&r.ok;++j){
            auto k=r.enumeration<UnitKind>(4);
            if(spec(k).producer!=b.kind||!b.complete())return false;
            b.queue.push_back(k);
        }
        if(b.queue.empty()?b.trainRemaining!=0:b.trainRemaining>spec(b.queue.front()).train)return false;
        b.hasRally=r.count(1);b.rally=r.cell();
        if(fileVersion>=14)b.rallyNode=r.range(-1,511);
        if(b.rallyNode>=0&&(!b.hasRally||b.kind!=BuildingKind::Core))return false;
        if(b.hasRally&&(!b.complete()||!Match::producer(b.kind)||m.water(b.rally)))return false;
        m.buildings.push_back(std::move(b));
    }
    const auto nodes=r.count(512);
    if(nodes+std::count_if(m.buildings.begin(),m.buildings.end(),[](const auto& b){return b.kind==BuildingKind::Garden&&!b.complete();})>512)return false;
    std::set<int> liveResources;
    for(unsigned i=0;i<nodes&&r.ok;++i){
        Node n;n.cell=r.cell();n.kind=r.count(3);n.remaining=r.range(0,260);n.garden=r.number();
        if(m.water(n.cell)||n.garden>=m.nextId)return false;
        if(n.garden){
            if(n.kind!=3||n.remaining>180)return false;
            if(auto* b=m.building(n.garden);b&&(b->kind!=BuildingKind::Garden||!b->complete()||!same(b->cell,n.cell)))return false;
            if(m.unit(n.garden))return false;
        }
        if(n.remaining&&(!n.garden||m.building(n.garden))&&
           !liveResources.insert(n.cell.y*width+n.cell.x).second)return false;
        if(n.remaining&&!n.garden&&m.buildingAt(n.cell))return false;
        m.nodes.push_back(n);
    }
    for(const auto& b:m.buildings)if(b.rallyNode>=0){
        if(std::size_t(b.rallyNode)>=m.nodes.size())return false;
        const auto& node=m.nodes[b.rallyNode];
        if(!same(node.cell,b.rally))return false;
        if(const auto* garden=m.building(node.garden);garden&&garden->owner!=b.owner)return false;
    }
    if(m.population(0)>60||m.population(1)>60)return false;
    for(auto& u:m.units){
        if(u.node>=int(m.nodes.size())||u.resumeNode>=int(m.nodes.size())||m.blocked(m.cell(u)))return false;
        if(u.order==Order::Gather&&(u.node<0||u.cargo>=8))return false;
        if(u.order==Order::Escort&&!m.validEscortTarget(u,u.target))return false;
        if(u.lastSeenTarget){
            if(const auto* target=m.unit(u.target);target&&target->owner==u.owner)return false;
            if(const auto* target=m.building(u.target);target&&target->owner==u.owner)return false;
        }
        if(u.order==Order::Deliver&&(u.cargo==0||!u.target))return false;
        if((u.order==Order::Build||u.order==Order::Repair||u.order==Order::Attack)&&!u.target)return false;
        if(auto* b=m.building(u.target);b&&(u.order==Order::Build||u.order==Order::Repair||u.order==Order::Deliver)&&b->owner!=u.owner)return false;
    }
    s.cameraX=r.range(-1000,1000);s.cameraY=r.range(-1000,1000);s.zoom=r.real(.75f,1.75f);s.sounds=r.count(1);
    if(fileVersion>=5){
        s.formation=r.enumeration<Formation>(2);
        for(auto& group:s.squads.groups)if(!readOwnedIds(r,m,group))return false;
        if(!readOwnedIds(r,m,s.selection))return false;
        s.selectedBuilding=r.number();
        if(s.selectedBuilding){
            const auto* b=m.building(s.selectedBuilding);
            if(!b||b->owner!=0||!s.selection.empty())return false;
        }
    }
    if(fileVersion>=6)for(auto& u:m.units){
        u.stance=r.enumeration<Stance>(static_cast<unsigned>(Stance::Passive));
        if(u.kind==UnitKind::Crew&&u.stance!=Stance::Defensive)return false;
    }
    if(fileVersion>=7)for(auto& t:m.teams){
        bool padding=false;
        for(unsigned i=0;i<researchJobLimit-1;++i){
            auto kind=r.enumeration<Research>(4);
            if(kind==Research::None)padding=true;
            else if(padding)return false;
            else t.researchQueue.push_back(kind);
        }
    }
    for(const auto& t:m.teams)if(!Match::validResearchQueue(t))return false;
    if(m.mission==Mission::SignalNetwork){
        m.signalTicks=r.count(signalHoldTicks);
        if(m.signalTicks>m.elapsed||(m.signalTicks&&m.controlledSignals()<2))return false;
        for(const auto& b:m.buildings)if(m.signalSite(b.cell))return false;
        for(const auto& n:m.nodes)if(m.signalSite(n.cell))return false;
    }
    if(fileVersion>=11){
        s.speed=r.enumeration<Speed>(speedCount-1);
        m.statsSince=r.wide();if(m.statsSince>m.elapsed+1)return false;
        for(auto& t:m.teams)for(auto& value:t.stats.values){
            value=r.wide();if(value>statMax)return false;
        }
    }else m.statsSince=m.elapsed+1; // legacy records are unknown, not zero lifetime totals
    if(fileVersion>=12)for(auto& u:m.units){
        const auto count=r.count(waypointLimit);
        if(count&&!Match::travelOrder(u.order))return false;
        for(unsigned i=0;i<count&&r.ok;++i){
            const auto goal=r.cell();
            const bool engage=r.count(1);
            if(m.water(goal)||(engage&&u.kind==UnitKind::Crew))return false;
            u.waypoints.push_back({goal,engage});
        }
    }
    if(m.result!=m.outcome())return false;
    if(!r.ok||r.pos>r.end||r.end-r.pos!=s.explored.size())return false;
    for(auto& v:s.explored){v=bytes[r.pos++];if(v>1)return false;}
    out=std::move(s);return true;
}
inline bool read(const std::filesystem::path& path,Snapshot& out){
    if(path.empty())return false;
    std::ifstream in(path,std::ios::binary|std::ios::ate);
    if(!in)return false;
    auto n=in.tellg();if(n<=0||n>static_cast<std::streamoff>(maxBytes))return false;
    Bytes bytes(static_cast<std::size_t>(n));in.seekg(0);
    if(!in.read(reinterpret_cast<char*>(bytes.data()),n))return false;
    return decode(bytes,out);
}
inline bool write(const std::filesystem::path& path,const Snapshot& s){
    if(path.empty())return false;
    auto bytes=encode(s);
    Snapshot checked;if(!decode(bytes,checked))return false;
    auto temp=path;temp+=".tmp";
    {
        std::ofstream out(temp,std::ios::binary|std::ios::trunc);
        if(!out)return false;
        out.write(reinterpret_cast<const char*>(bytes.data()),static_cast<std::streamsize>(bytes.size()));
        out.close();
        if(!out){std::error_code ec;std::filesystem::remove(temp,ec);return false;}
    }
    std::error_code ec;std::filesystem::rename(temp,path,ec);
    if(ec){std::error_code ignored;std::filesystem::remove(temp,ignored);return false;}
    return true;
}
}
