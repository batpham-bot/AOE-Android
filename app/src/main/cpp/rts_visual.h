#pragma once
#include <SDL.h>
#include "rts_match.h"
#include <initializer_list>

namespace aoe::rts::visual {
// All artwork is original vector geometry, generated from the independent
// match's logical state. No imported asset, sprite or map is used here.
inline SDL_Color shade(SDL_Color c,int delta){
    return {Uint8(std::clamp(int(c.r)+delta,0,255)),Uint8(std::clamp(int(c.g)+delta,0,255)),
            Uint8(std::clamp(int(c.b)+delta,0,255)),c.a};
}
inline SDL_Color dim(SDL_Color c){return {Uint8(c.r/2),Uint8(c.g/2),Uint8(c.b/2),c.a};}
inline SDL_FPoint p(float x,float y){return {x,y};}
struct Mesh {
    std::vector<SDL_Vertex> vertices;
    void tri(SDL_FPoint a,SDL_FPoint b,SDL_FPoint c,SDL_Color color){
        for(auto point:{a,b,c})vertices.push_back({point,color,{0,0}});
    }
    // Convex polygons, triangulated as a fan.
    void poly(std::initializer_list<SDL_FPoint> points,SDL_Color color){
        if(points.size()<3)return;
        auto a=points.begin();for(auto b=a+1;b+1!=points.end();++b)tri(*a,*b,*(b+1),color);
    }
    void rect(float x,float y,float w,float h,SDL_Color c){poly({p(x,y),p(x+w,y),p(x+w,y+h),p(x,y+h)},c);}
    void diamond(float x,float y,float w,float h,SDL_Color c){poly({p(x,y-h),p(x+w,y),p(x,y+h),p(x-w,y)},c);}
    void line(float x,float y,float ex,float ey,float size,SDL_Color c){
        const float len=std::hypot(ex-x,ey-y);
        if(len<.01f)return;
        const float dx=(ey-y)*size/(2*len),dy=(x-ex)*size/(2*len);
        poly({p(x+dx,y+dy),p(ex+dx,ey+dy),p(ex-dx,ey-dy),p(x-dx,y-dy)},c);
    }
    // A prism sits on the tile plane; right and left walls have different light.
    void block(float x,float y,float w,float d,float h,SDL_Color base,SDL_Color top){
        poly({p(x-w,y-h),p(x,y+d-h),p(x,y+d),p(x-w,y)},shade(base,-16));
        poly({p(x,y+d-h),p(x+w,y-h),p(x+w,y),p(x,y+d)},shade(base,-32));
        diamond(x,y-h,w,d,top);
    }
    bool draw(SDL_Renderer* r)const{
        return vertices.empty()||SDL_RenderGeometry(r,nullptr,vertices.data(),int(vertices.size()),nullptr,0)==0;
    }
};
inline unsigned detail(int x,int y){return unsigned(x*37+y*71+x*y*11)&15u;}
inline SDL_Color terrainColor(Mission mission,int x,int y){
    if(water(mission,{x,y}))return shade({25,79,109,255},int(detail(x,y))/2);
    SDL_Color c=mission==Mission::SupplyCrossing?SDL_Color{119,111,83,255}:
        mission==Mission::HoldRelay?SDL_Color{91,108,115,255}:SDL_Color{88,121,100,255};
    return shade(c,int(detail(x,y))-7);
}
inline void tile(Mesh& m,Mission mission,int tx,int ty,float x,float y,bool explored,bool visible){
    if(!explored){m.diamond(x,y,20,10,{9,16,24,255});return;}
    auto c=terrainColor(mission,tx,ty);if(!visible)c=dim(c);
    m.tri(p(x,y-10),p(x+20,y),p(x,y+1),shade(c,3));
    m.tri(p(x,y-10),p(x,y+1),p(x-20,y),shade(c,7));
    m.tri(p(x+20,y),p(x,y+10),p(x,y+1),shade(c,-7));
    m.tri(p(x-20,y),p(x,y+1),p(x,y+10),shade(c,-3));
    if(water(mission,{tx,ty})){
        if(visible){
            m.line(x-11,y-1,x-3,y-1,.8f,shade(c,23));
            m.line(x+2,y+3,x+9,y+3,.8f,shade(c,15));
            // Thin shore highlights only on edges touching land.
            const std::array<Cell,4> neighbors{{{tx+1,ty},{tx,ty+1},{tx-1,ty},{tx,ty-1}}};
            const std::array<SDL_FPoint,4> corners{{p(x+20,y),p(x,y+10),p(x-20,y),p(x,y-10)}};
            for(unsigned i=0;i<4;++i)if(inside(neighbors[i])&&!water(mission,neighbors[i])){
                auto a=corners[i],b=corners[(i+1)%4];m.line(a.x,a.y,b.x,b.y,1,shade(c,40));
            }
        }
    }else if(visible){
        const auto d=detail(tx,ty);const float ox=float(int(d)-7);
        m.tri(p(x+ox-2,y+1),p(x+ox,y-2),p(x+ox+2,y+1),shade(c,-15));
        m.tri(p(x-ox-2,y+3),p(x-ox,y+1),p(x-ox+3,y+3),shade(c,15));
    }
}
inline int buildingHeight(BuildingKind kind){
    switch(kind){case BuildingKind::Core:return 43;case BuildingKind::Tower:return 47;
        case BuildingKind::Garden:return 12;case BuildingKind::Barrier:return 18;
        case BuildingKind::Habitat:return 28;case BuildingKind::Depot:return 28;
        case BuildingKind::Yard:return 32;default:return 37;}
}
inline int unitHeight(UnitKind kind){return kind==UnitKind::Ram?25:kind==UnitKind::Rover?19:27;}
inline int nodeHeight(unsigned kind){return kind==0?32:kind==1?19:kind==2?14:15;}
inline void node(Mesh& m,unsigned kind,float x,float y,SDL_Color accent){
    m.diamond(x,y+2,16,7,{36,49,43,255});
    if(kind==0){
        for(auto q:std::array<SDL_FPoint,3>{{p(x+5,y-2),p(x-6,y),p(x+1,y+3)}}){
            m.rect(q.x-1,q.y-14,3,15,{111,84,55,255});
            m.poly({p(q.x,q.y-31),p(q.x+9,q.y-12),p(q.x+1,q.y-7),p(q.x-8,q.y-13)},shade(accent,-12));
            m.tri(p(q.x,q.y-31),p(q.x+1,q.y-7),p(q.x-8,q.y-13),shade(accent,17));
        }
    }else if(kind==1){
        for(auto q:std::array<SDL_FPoint,3>{{p(x-6,y),p(x+5,y-2),p(x+1,y+4)}}){
            m.poly({p(q.x-5,q.y-3),p(q.x-3,q.y-16),p(q.x+2,q.y-21),p(q.x+6,q.y-5),p(q.x+1,q.y+1)},shade(accent,-16));
            m.tri(p(q.x-3,q.y-16),p(q.x+2,q.y-21),p(q.x+1,q.y+1),shade(accent,30));
        }
    }else if(kind==2){
        for(auto q:std::array<SDL_FPoint,3>{{p(x-7,y),p(x+6,y-2),p(x+1,y+4)}}){
            m.poly({p(q.x-6,q.y-3),p(q.x-3,q.y-10),p(q.x+4,q.y-13),p(q.x+7,q.y-4),p(q.x+2,q.y+2)},shade(accent,-20));
            m.poly({p(q.x-6,q.y-3),p(q.x-3,q.y-10),p(q.x+4,q.y-13),p(q.x+2,q.y-5)},shade(accent,18));
        }
    }else{
        m.block(x-6,y-2,8,4,9,{130,94,68,255},accent);
        m.block(x+6,y+1,8,4,11,{130,94,68,255},shade(accent,15));
        m.line(x-1,y-10,x+6,y-6,2,{239,210,165,255});
    }
}
inline void building(Mesh& m,const Building& b,float x,float y,SDL_Color accent,bool selected){
    const SDL_Color wall{101,123,135,255},roof{156,180,184,255},dark{38,55,66,255};
    m.diamond(x,y,20,10,selected?SDL_Color{237,217,126,255}:SDL_Color{36,52,54,255});
    m.diamond(x,y-1,18,8,{56,72,78,255});
    if(!b.complete()){
        const float progress=float(b.work)/std::max(1,spec(b.kind).work);
        m.block(x,y-1,16,7,4+8*progress,{88,94,93,255},{154,141,109,255});
        for(auto q:std::array<SDL_FPoint,4>{{p(x-14,y-1),p(x+14,y-1),p(x,y+6),p(x,y-8)}}){
            m.line(q.x,q.y,q.x,q.y-18,2,{207,171,97,255});
        }
        m.line(x-14,y-19,x,y-12,2,accent);m.line(x+14,y-19,x,y-12,2,accent);
        return;
    }
    switch(b.kind){
        case BuildingKind::Core:
            m.block(x,y-2,16,8,22,wall,roof);
            m.block(x,y-24,11,5,9,dark,accent);
            m.diamond(x,y-36,7,4,shade(accent,26));
            m.line(x,y-37,x,y-42,2,shade(accent,40));
            m.poly({p(x-7,y-5),p(x-7,y-16),p(x,y-12),p(x,y-1)},dark);
            break;
        case BuildingKind::Habitat:
            m.block(x,y-1,14,7,14,wall,roof);
            m.poly({p(x-14,y-15),p(x-5,y-29),p(x+15,y-20),p(x,y-8)},accent);
            m.poly({p(x-5,y-29),p(x+15,y-20),p(x+14,y-15),p(x+5,y-17)},shade(accent,-24));
            m.rect(x-3,y-9,6,9,dark);break;
        case BuildingKind::Depot:
            m.block(x,y-2,16,7,12,wall,dark);
            m.block(x-7,y-13,7,4,8,{138,109,76,255},shade(accent,-8));
            m.block(x+6,y-10,7,4,10,{138,109,76,255},accent);
            m.line(x-12,y-4,x+2,y+3,2,accent);break;
        case BuildingKind::Garden:
            m.diamond(x,y-1,17,8,{125,91,65,255});
            for(int i=-2;i<=2;++i){float dx=5*i;
                m.line(x+dx-6,y-2+2*i,x+dx+5,y+2+2*i,2,{128,183,84,255});
                m.line(x+dx,y+2*i,x+dx,y-7+2*i,2,{185,206,108,255});
            }
            break;
        case BuildingKind::Yard:
            m.block(x,y-1,16,7,13,wall,dark);
            m.block(x-7,y-13,8,4,12,wall,accent);
            m.line(x+9,y-2,x+9,y-22,3,roof);m.line(x+9,y-22,x-4,y-28,3,accent);
            m.rect(x+4,y-10,8,6,dark);break;
        case BuildingKind::MachineShop:
            m.block(x,y,17,8,18,wall,roof);
            m.block(x-7,y-18,8,4,9,dark,accent);
            m.block(x+8,y-18,4,3,18,wall,shade(accent,15));
            m.poly({p(x-12,y-6),p(x-12,y-16),p(x-2,y-10),p(x-2,y-1)},dark);break;
        case BuildingKind::Tower:
            m.block(x,y,10,5,31,wall,roof);
            m.block(x,y-31,14,6,7,dark,accent);
            m.line(x,y-43,x+11,y-39,4,shade(accent,22));
            m.line(x,y-42,x,y-47,2,roof);
            m.rect(x-3,y-24,6,13,dark);break;
        case BuildingKind::Barrier:
            m.block(x,y,17,5,11,wall,roof);
            m.block(x-10,y-10,5,3,6,dark,accent);m.block(x+10,y-10,5,3,6,dark,accent);
            break;
    }
}
inline void unit(Mesh& m,const Unit& u,float x,float y,SDL_Color accent,bool selected,std::uint64_t tick){
    const SDL_Color dark{35,48,58,255},metal{174,190,193,255};
    const bool moving=u.next<u.route.size()&&u.order!=Order::Idle;
    if(selected)m.diamond(x,y+1,12,6,{242,222,135,255});
    else m.diamond(x,y+2,10,5,{27,43,45,255});
    const auto glow=u.flash?SDL_Color{255,220,117,255}:accent;
    if(u.kind==UnitKind::Rover||u.kind==UnitKind::Ram){
        const float w=u.kind==UnitKind::Ram?13:10;
        m.block(x,y,w,5,6,dark,shade(metal,-25));
        m.block(x,y-6,w-3,4,7,metal,accent);
        if(u.kind==UnitKind::Ram){m.block(x,y-13,6,3,8,dark,glow);m.line(x,y-18,x+13,y-15,4,metal);}
        else{m.line(x-5,y-12,x+8,y-9,3,glow);m.diamond(x,y-16,4,2,metal);}
        return;
    }
    const float gait=moving?float(int((tick/3+u.id)%4)-1):0;
    m.line(x-3,y-8,x-3+gait,y,4,dark);m.line(x+3,y-8,x+3-gait,y-1,4,metal);
    m.poly({p(x-6,y-19),p(x+6,y-19),p(x+5,y-8),p(x,y-5),p(x-5,y-8)},accent);
    m.poly({p(x-4,y-22),p(x-3,y-27),p(x+3,y-27),p(x+5,y-22),p(x+3,y-19),p(x-3,y-19)},metal);
    m.rect(x-3,y-22,6,2,dark);
    if(u.kind==UnitKind::Crew){
        m.rect(x-8,y-16,4,7,dark);m.line(x+6,y-15,x+9,y-8,2,metal);
    }else if(u.kind==UnitKind::Guard){
        m.poly({p(x-10,y-16),p(x-4,y-19),p(x-2,y-10),p(x-7,y-5),p(x-10,y-9)},shade(accent,-24));
        m.line(x+5,y-16,x+12,y-8,3,glow);
    }else{
        m.line(x-5,y-15,x+12,y-12,4,dark);m.line(x+4,y-13,x+13,y-11,2,glow);
    }
}
}
