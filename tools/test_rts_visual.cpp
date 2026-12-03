#include "rts_visual.h"
#include <cassert>
#include <iostream>
using namespace aoe::rts;
using namespace aoe::rts::visual;
void check(const Mesh& mesh){
    assert(!mesh.vertices.empty()&&mesh.vertices.size()%3==0&&mesh.vertices.size()<100000);
    for(const auto& v:mesh.vertices){
        assert(std::isfinite(v.position.x)&&std::isfinite(v.position.y));
        assert(v.color.a==255);
    }
}
int main(int argc,char** argv){
    Mesh terrain,art;
    constexpr SDL_Color team{83,213,202,255};
    constexpr SDL_Color resource[]{SDL_Color{107,188,132,255},SDL_Color{230,183,81,255},
                                   SDL_Color{155,183,204,255},SDL_Color{225,125,111,255}};
    // Draw all terrain states and entity types using the actual renderer input.
    for(unsigned mission=0;mission<missionCount;++mission){
        for(int y=0;y<height;++y)for(int x=0;x<width;++x)
            tile(terrain,static_cast<Mission>(mission),x,y,float(70+(x-y)*20+300),
                 float(20+(x+y)*10),true,(x+y)%3!=0);
        check(terrain);terrain.vertices.clear();
    }
    for(unsigned i=0;i<8;++i){
        Building b;b.kind=static_cast<BuildingKind>(i);b.hp=spec(b.kind).hp;b.work=spec(b.kind).work;
        Mesh one;building(one,b,60+i*105,180,team,i==0);check(one);
        art.vertices.insert(art.vertices.end(),one.vertices.begin(),one.vertices.end());
        if(b.kind!=BuildingKind::Core){b.work=0;Mesh incomplete;building(incomplete,b,60+i*105,245,team,false);check(incomplete);art.vertices.insert(art.vertices.end(),incomplete.vertices.begin(),incomplete.vertices.end());}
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
    std::cout<<"All terrain themes, fog states, 8 building types, construction states, 5 units and 4 nodes produced bounded meshes\n";
}
