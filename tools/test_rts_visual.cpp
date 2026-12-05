#include "rts_visual.h"
#include <cassert>
#include <iostream>
using namespace aoe::rts;
using namespace aoe::rts::visual;
void check(const Mesh& mesh,std::size_t maxVertices=100000){
    assert(!mesh.vertices.empty()&&mesh.vertices.size()%3==0&&mesh.vertices.size()<maxVertices);
    for(const auto& v:mesh.vertices){
        assert(std::isfinite(v.position.x)&&std::isfinite(v.position.y));
        assert(v.color.a==255);
    }
}
bool identical(const Mesh& a,const Mesh& b){
    if(a.vertices.size()!=b.vertices.size())return false;
    for(std::size_t i=0;i<a.vertices.size();++i){
        auto x=a.vertices[i],y=b.vertices[i];
        if(x.position.x!=y.position.x||x.position.y!=y.position.y||x.color.r!=y.color.r||
           x.color.g!=y.color.g||x.color.b!=y.color.b||x.color.a!=y.color.a)return false;
    }
    return true;
}
void checkTerrain(){
    for(unsigned mission=0;mission<missionCount;++mission){
        auto m=static_cast<Mission>(mission);
        const auto board=boardSize(m);
        for(int y=0;y<board.rows;++y)for(int x=0;x<board.columns;++x){
            Mesh visible,repeat,fog,hidden;
            tile(visible,m,x,y,0,0,true,true);
            tile(repeat,m,x,y,0,0,true,true);
            tile(fog,m,x,y,0,0,true,false);
            tile(hidden,m,x,y,0,0,false,false);
            check(visible);check(fog);check(hidden);
            assert(identical(visible,repeat)&&!identical(visible,fog));
            assert(hidden.vertices.size()==6&&fog.vertices.size()==9);
            for(const auto& v:visible.vertices)
                assert(std::abs(v.position.x)+2*std::abs(v.position.y)<=20.05f);
        }
    }
}
void skirmishTerrain(){
    Match a,b;a.reset(Mission::Skirmish,Difficulty::Standard,1);
    b.reset(Mission::Skirmish,Difficulty::Standard,731);
    for(int y=0;y<a.board().rows;++y)for(int x=0;x<a.board().columns;++x){
        if(a.water({x,y})==b.water({x,y}))continue;
        Mesh first,second,hiddenFirst,hiddenSecond;
        tile(first,a.mission,x,y,0,0,true,true,a.mapCode);
        tile(second,b.mission,x,y,0,0,true,true,b.mapCode);
        assert(!identical(first,second));
        tile(hiddenFirst,a.mission,x,y,0,0,false,false,a.mapCode);
        tile(hiddenSecond,b.mission,x,y,0,0,false,false,b.mapCode);
        assert(identical(hiddenFirst,hiddenSecond));
        return;
    }
    assert(false&&"Expected different terrain for these map codes");
}
void checkMotion(SDL_Color team){
    for(unsigned i=0;i<5;++i){
        Unit u;u.kind=static_cast<UnitKind>(i);u.id=i+1;
        Mesh left,right;unit(left,u,0,0,team,false,0,Facing::DownLeft);unit(right,u,0,0,team,false,0,Facing::DownRight);
        check(left);check(right);assert(!identical(left,right));
        Mesh upLeft,upRight;unit(upLeft,u,0,0,team,false,0,Facing::UpLeft);unit(upRight,u,0,0,team,false,0,Facing::UpRight);
        check(upLeft);check(upRight);
        assert(!identical(left,upLeft)&&!identical(right,upRight)&&!identical(upLeft,upRight));
        {
            u.order=Order::Move;u.route.push_back({1,0});
            Mesh walk1,walk2;unit(walk1,u,0,0,team,false,0,Facing::DownRight);unit(walk2,u,0,0,team,false,2,Facing::DownRight);
            assert(!identical(walk1,walk2));
        }
    }
    Unit crew;crew.id=1;crew.order=Order::Gather;
    Mesh idle,work,cargo;unit(idle,crew,0,0,team,false,0,Facing::DownRight);
    unit(work,crew,0,0,team,false,0,Facing::DownRight,true);assert(!identical(idle,work));
    crew.cargo=3;unit(cargo,crew,0,0,team,false,0,Facing::DownRight,true);assert(!identical(work,cargo));
    Unit guard;guard.kind=UnitKind::Guard;
    Mesh normal,hit;unit(normal,guard,0,0,team,false,0,Facing::DownRight);
    guard.flash=3;unit(hit,guard,0,0,team,false,0,Facing::DownRight);assert(!identical(normal,hit));
    Mesh sparks;impact(sparks,0,0,4,team);check(sparks);
    Building b;b.kind=BuildingKind::Core;b.hp=spec(b.kind).hp;b.work=spec(b.kind).work;
    Mesh flag1,flag2;building(flag1,b,0,0,team,false,0);building(flag2,b,0,0,team,false,4);
    assert(!identical(flag1,flag2));
    b.kind=BuildingKind::Habitat;b.work=0;
    Mesh start,progress;building(start,b,0,0,team,false);b.work=spec(b.kind).work/2;
    building(progress,b,0,0,team,false);assert(!identical(start,progress));
    for(unsigned kind=0;kind<3;++kind){
        Mesh full,low;node(full,kind,0,0,team,260);node(low,kind,0,0,team,20);
        assert(full.vertices.size()>low.vertices.size());
    }
}
int main(int argc,char** argv){
    Mesh terrain,art;
    constexpr SDL_Color team{83,213,202,255};
    constexpr SDL_Color resource[]{SDL_Color{107,188,132,255},SDL_Color{230,183,81,255},
                                   SDL_Color{155,183,204,255},SDL_Color{225,125,111,255}};
    checkTerrain();skirmishTerrain();checkMotion(team);
    Mesh neutral,own,enemy,contested,fogOwn,fogEnemy;
    signal(neutral,0,0,SignalState::Neutral,true,0);
    signal(own,0,0,SignalState::Friendly,true,0);
    signal(enemy,0,0,SignalState::Hostile,true,0);
    signal(contested,0,0,SignalState::Contested,true,0);
    signal(fogOwn,0,0,SignalState::Friendly,false,7);
    signal(fogEnemy,0,0,SignalState::Hostile,false,0);
    for(auto* mesh:{&neutral,&own,&enemy,&contested,&fogOwn,&fogEnemy})check(*mesh,150);
    assert(!identical(neutral,own)&&!identical(own,enemy)&&!identical(enemy,contested));
    assert(identical(fogOwn,fogEnemy));
    // Draw all terrain states and entity types using the actual renderer input.
    for(unsigned mission=0;mission<missionCount;++mission){
        const auto board=boardSize(static_cast<Mission>(mission));
        for(int y=0;y<board.rows;++y)for(int x=0;x<board.columns;++x)
            tile(terrain,static_cast<Mission>(mission),x,y,float(70+(x-y)*20+300),
                 float(20+(x+y)*10),true,(x+y)%3!=0);
        check(terrain,std::size_t(board.cells())*100);terrain.vertices.clear();
    }
    for(unsigned i=0;i<buildingSpecs.size();++i){
        Building b;b.kind=static_cast<BuildingKind>(i);b.hp=spec(b.kind).hp;b.work=spec(b.kind).work;
        Mesh one;building(one,b,48+i*91,180,team,i==0);check(one);
        art.vertices.insert(art.vertices.end(),one.vertices.begin(),one.vertices.end());
        if(b.kind!=BuildingKind::Core){b.work=0;Mesh incomplete;building(incomplete,b,48+i*91,245,team,false);check(incomplete);art.vertices.insert(art.vertices.end(),incomplete.vertices.begin(),incomplete.vertices.end());}
    }
    for(unsigned i=0;i<5;++i){
        Unit u;u.kind=static_cast<UnitKind>(i);u.id=i+1;
        Mesh one;unit(one,u,60+i*105,330,team,i==1,12);check(one);art.vertices.insert(art.vertices.end(),one.vertices.begin(),one.vertices.end());
    }
    for(unsigned i=0;i<4;++i){
        Mesh one;node(one,i,60+i*105,410,resource[i]);check(one);art.vertices.insert(art.vertices.end(),one.vertices.begin(),one.vertices.end());
    }
    for(int y=0;y<4;++y)for(int x=0;x<16;++x)tile(terrain,Mission::SupplyCrossing,x,y,float(80+(x-y)*40),float(32+(x+y)*4),x>=2,x>=5);
    check(terrain);check(art);
#ifdef AOE_RENDER_SMOKE
    assert(argc==2&&SDL_Init(0)==0);
    auto* surface=SDL_CreateRGBSurfaceWithFormat(0,960,480,32,SDL_PIXELFORMAT_RGBA32);assert(surface);
    auto* renderer=SDL_CreateSoftwareRenderer(surface);assert(renderer);
    SDL_SetRenderDrawColor(renderer,18,27,35,255);SDL_RenderClear(renderer);
    assert(terrain.draw(renderer)&&art.draw(renderer));
    SDL_RenderPresent(renderer);assert(SDL_SaveBMP(surface,argv[1])==0);
    SDL_DestroyRenderer(renderer);SDL_FreeSurface(surface);SDL_Quit();
#else
    (void)argc;(void)argv;
#endif
    std::cout<<"All terrain themes, fog states, 10 building types, construction states, 5 units and 4 nodes produced bounded meshes; deterministic terrain, fog bounds, pose changes and construction passed\n";
}
