#include "rts_visual.h"
#include "rts_audio.h"
#include "rts_save.h"
#include <cassert>
#include <iostream>

using namespace aoe;
using namespace aoe::rts;
using namespace aoe::rts::visual;
namespace s=aoe::rts::save;
constexpr SDL_Color teal{83,213,202,255};
static void mesh(const Mesh& m,std::size_t limit){
    assert(!m.vertices.empty()&&m.vertices.size()%3==0&&m.vertices.size()<=limit);
    for(const auto& v:m.vertices)assert(std::isfinite(v.position.x)&&std::isfinite(v.position.y)&&v.color.a==255);
}
static void strikes(){
    Match m;m.autoOpponent=false;m.units.clear();
    auto attacker=m.addUnit(0,UnitKind::Ranger,{4,4});
    auto target=m.addUnit(1,UnitKind::Guard,{7,4});
    auto* a=m.unit(attacker);auto* t=m.unit(target);
    m.teams[1].armor=1;t->hp=7;
    m.fire(*a,target);
    const auto* e=m.lastStrike(attacker);
    assert(e&&e->damage==6&&!e->lethal&&!e->structure&&e->owner==0&&e->kind==StrikeKind::Arrow);
    assert(e->tx==7&&e->ty==4&&t->hp==1);
    const auto pos=*e;t->x=8;t->y=5;
    assert(m.lastStrike(attacker)->tx==pos.tx&&m.lastStrike(attacker)->ty==pos.ty);
    a->cooldown=0;m.fire(*a,target);
    e=m.lastStrike(attacker);assert(e->lethal&&e->damage==1&&e->tx==8&&e->ty==5&&!m.unit(target));
    const auto fatal=*e;
    m.fire(*a,target);assert(m.strikes.size()==2); // no repeated dead hit
    auto b=m.addBuilding(1,BuildingKind::Habitat,{9,4},true);
    m.building(b)->hp=2;a->cooldown=0;m.fire(*a,b);
    assert(m.lastStrike(attacker)->structure&&m.lastStrike(attacker)->lethal&&m.lastStrike(attacker)->damage==2);
    m.tick();
    assert(!m.unit(target)&&!m.building(b)&&m.strikes.size()==3);
    for(unsigned age=1;age<fatal.lifetime();++age){
        Mesh effect;
        strikeEffect(effect,fatal,fatal.tick+age,p(0,0),p(80,20),teal);mesh(effect,400);
    }
    assert(visibleStrike(fatal,1,[](float,float){return true;}));
    assert(!visibleStrike(fatal,1,[](float x,float){return x<5;}));
    assert(!visibleStrike(fatal,1,[](float x,float){return x>5;}));
    assert(!visibleStrike(fatal,16,[](float,float){return true;}));
    Mesh expired;strikeEffect(expired,fatal,16,p(0,0),p(80,20),teal);assert(expired.vertices.empty());
    // Feedback is deliberately not serialized. Simulation state remains exact.
    s::Snapshot snap,restored;snap.match=m;
    auto bytes=s::encode(snap);assert(s::decode(bytes,restored)&&restored.match.strikes.empty());
    assert(s::encode(restored)==bytes);
    for(int i=0;i<17;++i)m.tick();
    assert(m.strikes.empty());
    // Bounded under a full burst, with no repeated target or replay on reset.
    auto live=m.addBuilding(1,BuildingKind::Core,{11,3},true);
    for(unsigned i=0;i<strikeLimit+5;++i)assert(m.strike(attacker,0,StrikeKind::Siege,4,4,live,1));
    assert(m.strikes.size()==strikeLimit);
    m.reset();assert(m.strikes.empty()&&!m.lastStrike(attacker));
    m.autoOpponent=false;m.units.clear();
    auto tower=m.addBuilding(0,BuildingKind::Tower,{5,5},true);
    auto enemy=m.addUnit(1,UnitKind::Guard,{7,5});
    m.tick();
    assert(m.lastStrike(tower)&&m.lastStrike(tower)->kind==StrikeKind::Tower&&m.unit(enemy)->hp==60);
}
static void geometry(){
    assert(facingFor(1,0)==Facing::DownRight&&facingFor(0,1)==Facing::DownLeft);
    assert(facingFor(-1,0)==Facing::UpLeft&&facingFor(0,-1)==Facing::UpRight&&facingFor(0,0)==Facing::Auto);
    // A building outside the camera may still have a roof intersecting the view.
    assert(screenIntersects(100,150,18,55,0,0,200,100));
    assert(!screenIntersects(100,156,18,55,0,0,200,100));
    assert(!screenIntersects(-19,50,18,55,0,0,200,100));
    Mesh bars;healthBar(bars,0,0,5,10,20,teal);mesh(bars,12);
    for(unsigned mission=0;mission<missionCount;++mission){
        const auto b=boardSize(static_cast<Mission>(mission));
        for(int y=0;y<b.rows;++y)for(int x=0;x<b.columns;++x)if(water(static_cast<Mission>(mission),{x,y})){
            for(unsigned age:{0u,3u,9u,21u}){
                Mesh glint;waterGlints(glint,x,y,0,0,age);mesh(glint,12);
                for(auto v:glint.vertices)assert(std::abs(v.position.x)+2*std::abs(v.position.y)<=20.1f);
            }
        }
    }
    for(unsigned kind=0;kind<=unsigned(StrikeKind::Tower);++kind){
        for(bool lethal:{false,true}){
            StrikeEffect e{1,2,0,10,static_cast<StrikeKind>(kind),4,4,5,5,lethal,lethal,1};
            for(unsigned age=0;age<e.lifetime();++age){
                Mesh effect;strikeEffect(effect,e,age+1,p(0,0),p(100,50),teal);mesh(effect,400);
            }
        }
    }
}
static void sounds(){
    std::vector<std::vector<std::int16_t>> all;
    for(unsigned i=0;i<=unsigned(audio::Cue::Tower);++i){
        const auto c=static_cast<audio::Cue>(i);auto pcm=audio::synthesize(c);
        assert(!pcm.empty()&&pcm.front()==0&&pcm.back()==0&&pcm.size()<audio::rate/2);
        assert(pcm==audio::synthesize(c));
        assert(std::any_of(pcm.begin(),pcm.end(),[](auto v){return v!=0;}));
        for(auto v:pcm)assert(std::abs(int(v))<=6000);
        for(auto& prior:all)assert(prior!=pcm);
        all.push_back(std::move(pcm));
    }
    assert(audio::combatCue(audio::Cue::Siege)&&!audio::combatCue(audio::Cue::Completed));
}
int main(int argc,char** argv){
    strikes();geometry();sounds();
#ifdef AOE_RENDER_SMOKE
    assert(argc==2&&SDL_Init(0)==0);
    auto* surface=SDL_CreateRGBSurfaceWithFormat(0,960,540,32,SDL_PIXELFORMAT_RGBA32);assert(surface);
    auto* renderer=SDL_CreateSoftwareRenderer(surface);assert(renderer);
    SDL_SetRenderDrawColor(renderer,18,27,35,255);SDL_RenderClear(renderer);
    Mesh sample;
    // Show all direction poses of each independently designed type.
    for(unsigned kind=0;kind<unitSpecs.size();++kind)for(unsigned direction=0;direction<4;++direction){
        Unit u;u.kind=static_cast<UnitKind>(kind);u.id=kind+1;u.order=Order::Move;u.route.push_back({1,0});
        float x=85+kind*181,y=90+direction*90;
        for(int j=-1;j<=1;++j)for(int k=-1;k<=1;++k)tile(sample,Mission::TwinCrossings,8+j,8+k,x+(j-k)*20,y+(j+k)*10,true,true);
        unit(sample,u,x,y,teal,true,3,static_cast<Facing>(direction+1));
        healthBar(sample,x,y-48,35,70,28,teal);
    }
    for(unsigned i=0;i<4;++i){
        StrikeEffect e{1,2,0,12,static_cast<StrikeKind>(i),4,4,5,5,true,false,1};
        const auto x=80.f+240.f*i;
        strikeEffect(sample,e,3,p(x,470),p(x+100,480),teal);
    }
    assert(sample.draw(renderer));SDL_RenderPresent(renderer);assert(SDL_SaveBMP(surface,argv[1])==0);
    SDL_DestroyRenderer(renderer);SDL_FreeSurface(surface);SDL_Quit();
#else
    (void)argc;(void)argv;
#endif
    std::cout<<"Combat presentation: actual armor-adjusted hits, lethal snapshots, expiry, visibility, bounded effects, 4 directions, water mesh, ten unique cues and compatible saves passed\n";
}
