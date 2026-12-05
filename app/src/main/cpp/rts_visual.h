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
inline constexpr SDL_FPoint p(float x,float y){return {x,y};}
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
inline unsigned hash(unsigned x,unsigned y,unsigned salt=0){
    unsigned n=x*0x9e3779b9u+y*0x85ebca6bu+salt*0xc2b2ae35u;
    n^=n>>16;n*=0x7feb352du;n^=n>>15;n*=0x846ca68bu;return n^(n>>16);
}
inline SDL_Color mix(SDL_Color a,SDL_Color b,float f){
    f=std::clamp(f,0.f,1.f);
    return {Uint8(a.r+(b.r-a.r)*f),Uint8(a.g+(b.g-a.g)*f),Uint8(a.b+(b.b-a.b)*f),255};
}
inline float landscape(int x,int y){
    // Coherent, deterministic surface color, not a modified terrain map.
    const auto sample=[](unsigned a,unsigned b){return float(hash(a,b,3)&255u)/255.f;};
    const unsigned ix=unsigned(x)/4,iy=unsigned(y)/4;
    float fx=float(x%4)/4,fy=float(y%4)/4;fx=fx*fx*(3-2*fx);fy=fy*fy*(3-2*fy);
    const float a=sample(ix,iy)*(1-fx)+sample(ix+1,iy)*fx;
    const float b=sample(ix,iy+1)*(1-fx)+sample(ix+1,iy+1)*fx;
    return a*(1-fy)+b*fy;
}
inline SDL_Color terrainColor(Mission mission,int x,int y,unsigned mapCode=defaultMapCode){
    const int small=int(hash(unsigned(x),unsigned(y),1)%9)-4;
    if(water(mission,{x,y},mapCode))return shade({36,89,101,255},small);
    const SDL_Color grass=mission==Mission::SupplyCrossing?SDL_Color{139,139,91,255}:
        mission==Mission::HoldRelay?SDL_Color{94,128,105,255}:mission==Mission::TwinCrossings?SDL_Color{101,137,108,255}:SDL_Color{114,143,78,255};
    const SDL_Color earth=mission==Mission::SupplyCrossing?SDL_Color{177,144,99,255}:
        mission==Mission::HoldRelay?SDL_Color{123,124,105,255}:mission==Mission::TwinCrossings?SDL_Color{147,133,102,255}:SDL_Color{156,134,87,255};
    const float dirt=std::clamp((landscape(x,y)-.24f)*1.55f,0.f,.92f);
    return shade(mix(grass,earth,dirt),small);
}
inline void oval(Mesh& m,float x,float y,float w,float h,SDL_Color c){
    constexpr std::array<SDL_FPoint,10> ring{{p(1,0),p(.81f,.59f),p(.31f,.95f),p(-.31f,.95f),
        p(-.81f,.59f),p(-1,0),p(-.81f,-.59f),p(-.31f,-.95f),p(.31f,-.95f),p(.81f,-.59f)}};
    for(unsigned i=0;i<ring.size();++i){
        const auto a=ring[i],b=ring[(i+1)%ring.size()];
        m.tri(p(x,y),p(x+a.x*w,y+a.y*h),p(x+b.x*w,y+b.y*h),c);
    }
}
inline SDL_Color signalColor(SignalState state){
    switch(state){
        case SignalState::Friendly:return {99,231,199,255};
        case SignalState::Hostile:return {245,145,79,255};
        case SignalState::Contested:return {250,213,99,255};
        default:return {218,222,208,255};
    }
}
inline void signal(Mesh& m,float x,float y,SignalState state,bool visible,std::uint64_t tick){
    auto c=visible?signalColor(state):dim(signalColor(SignalState::Neutral));
    const float pulse=visible&&state==SignalState::Contested?float(tick%20)/20.f:0.f;
    m.diamond(x,y,19,9,shade(c,-75));
    m.diamond(x,y,15,7,shade(c,-35));
    m.diamond(x,y,11,5,shade(c,-64));
    m.block(x,y,5,3,3,shade(c,-40),shade(c,-10));
    m.line(x,y-3,x,y-28,2,shade(c,-24));
    m.poly({p(x,y-28),p(x+13,y-25+pulse*3),p(x+9,y-18),p(x,y-20)},c);
}
inline void shadow(Mesh& m,float x,float y,float w,float h){
    // The shadow uses muted local-looking tones rather than black tile boxes.
    oval(m,x+3,y+2,w,h,{63,76,49,255});
    oval(m,x+2,y+2,w*.78f,h*.74f,{49,61,42,255});
}
inline void tuft(Mesh& m,float x,float y,float h,SDL_Color c){
    m.tri(p(x-3,y),p(x-3,y-h*.7f),p(x,y),shade(c,-17));
    m.tri(p(x-1,y),p(x+1,y-h),p(x+2,y),c);
    m.tri(p(x+1,y),p(x+5,y-h*.45f),p(x+4,y),shade(c,12));
}
inline void tile(Mesh& m,Mission mission,int tx,int ty,float x,float y,bool explored,bool visible,unsigned mapCode=defaultMapCode){
    if(!explored){m.diamond(x,y,20,10,{10,19,23,255});return;}
    auto c=terrainColor(mission,tx,ty,mapCode);if(!visible)c=dim(c);
    const bool wet=water(mission,{tx,ty},mapCode);
    m.diamond(x,y,20,10,c);
    if(!visible){
        m.tri(p(x-20,y),p(x,y-10),p(x+20,y),shade(c,2));
        return;
    }
    if(wet){
        const auto seed=hash(unsigned(tx),unsigned(ty),5);
        for(unsigned i=0;i<3;++i){
            const float dy=float(int((seed>>(6*i+4))&3u)-1)*3.f;
            const int span=15-int(std::abs(dy))*2;
            const float dx=float(int((seed>>(6*i))%(2*span+1))-span);
            m.line(x+dx-3,y+dy,x+dx+3,y+dy,.7f,shade(c,14+int(i)*3));
        }
        const std::array<Cell,4> neighbors{{{tx+1,ty},{tx,ty+1},{tx-1,ty},{tx,ty-1}}};
        const std::array<SDL_FPoint,4> corners{{p(x+20,y),p(x,y+10),p(x-20,y),p(x,y-10)}};
        for(unsigned i=0;i<4;++i)if(inside(boardSize(mission),neighbors[i])&&!water(mission,neighbors[i],mapCode)){
            auto a=corners[i],b=corners[(i+1)%4];
            m.tri(a,b,p((a.x+b.x)*.43f+x*.14f,(a.y+b.y)*.43f+y*.14f),{122,145,120,255});
            m.line(a.x*.9f+x*.1f,a.y*.9f+y*.1f,b.x*.9f+x*.1f,b.y*.9f+y*.1f,1.1f,{173,195,167,255});
        }
        return;
    }
    // Irregular short marks remain inside the diamond; no grid/checker pattern.
    const auto seed=hash(unsigned(tx),unsigned(ty),7);
    for(unsigned i=0;i<6;++i){
        const auto n=hash(unsigned(tx),unsigned(ty),i+11);
        const float oy=float(int(n%13)-6);
        const int span=std::max(2,15-int(std::abs(oy))*2);
        const float ox=float(int((n>>8)%(2*span+1))-span);
        const float w=1+float((n>>16)%3);
        m.line(x+ox-w*.5f,y+oy,x+ox+w*.5f,y+oy+.35f,.7f,shade(c,int((n>>20)%23)-15));
    }
    if((seed&3u)==0&&landscape(tx,ty)<.64f){
        tuft(m,x+float(int(seed%11)-5),y+1,3.f+float((seed>>8)%3),shade(c,28));
    }else if((seed&7u)==3u){
        m.diamond(x+3,y+1,2.5f,1.2f,shade(c,22));
        m.diamond(x+3,y+1.6f,2.5f,.65f,shade(c,-20));
    }
}
inline void healthBar(Mesh& m,float x,float y,int hp,int maximum,int w,SDL_Color color){
    if(maximum<=0||w<=0)return;
    m.rect(x-w*.5f,y,float(w),3,{25,29,36,255});
    if(hp>0)m.rect(x-w*.5f,y,float(w*std::clamp(hp,0,maximum)/maximum),3,color);
}
inline bool screenIntersects(float x,float y,float half,float height,float left,float top,float right,float bottom){
    return x+half>=left&&x-half<=right&&y+12>=top&&y-height<=bottom;
}
inline void waterGlints(Mesh& m,int tx,int ty,float x,float y,std::uint64_t tick){
    const unsigned seed=hash(unsigned(tx),unsigned(ty),83);
    const unsigned phase=unsigned((tick/3+seed)%12);
    const float dy=float(int(seed%7)-3);
    const float dx=float(int(phase)-6);
    const int glow=phase<6?int(phase):12-int(phase);
    m.line(x+dx-3,y+dy,x+dx+3,y+dy,.8f,shade({69,121,133,255},glow*3));
    if((seed&3u)==0)m.line(x-dx-2,y-dy+2,x-dx+2,y-dy+2,.7f,{89,141,145,255});
}
inline int buildingHeight(BuildingKind kind){
    switch(kind){case BuildingKind::Core:return 56;case BuildingKind::Tower:return 63;
        case BuildingKind::Garden:return 13;case BuildingKind::Barrier:return 22;
        case BuildingKind::Habitat:return 38;case BuildingKind::Depot:return 36;
        case BuildingKind::Yard:return 39;default:return 48;}
}
inline int buildingHalf(BuildingKind){return 21;}
inline int unitHeight(UnitKind kind){return kind==UnitKind::Ram?31:kind==UnitKind::Rover?28:38;}
inline int unitHalf(UnitKind kind){return kind==UnitKind::Ram?17:kind==UnitKind::Rover?15:14;}
inline int nodeHeight(unsigned kind){return kind==0?45:kind==1?24:kind==2?21:20;}
inline int nodeHalf(unsigned){return 19;}
inline void foliage(Mesh& m,float x,float y,float w,float h,SDL_Color c){
    // Asymmetric canopy lobes and light-facing leaf clusters.
    oval(m,x,y,w,h,shade(c,-22));
    oval(m,x-w*.38f,y-h*.18f,w*.68f,h*.83f,c);
    oval(m,x+w*.28f,y-h*.36f,w*.59f,h*.72f,shade(c,11));
    oval(m,x-w*.12f,y-h*.66f,w*.60f,h*.49f,shade(c,22));
    for(int i=0;i<4;++i){
        const float dx=float(i-2)*w*.37f;
        m.diamond(x+dx,y-h*.42f+float((i%2))*3,w*.19f,h*.13f,shade(c,34-i*4));
    }
}
inline void rock(Mesh& m,float x,float y,float w,float h,SDL_Color c,bool ore){
    const auto l=p(x-w,y-h*.28f),a=p(x-w*.62f,y-h*.8f),b=p(x+w*.18f,y-h),d=p(x+w*.82f,y-h*.55f),r=p(x+w,y-h*.1f),f=p(x+w*.15f,y+2);
    m.poly({l,a,b,d,r,f},shade(c,-21));
    m.poly({l,a,b,p(x+w*.1f,y-h*.48f)},shade(c,18));
    m.poly({b,d,r,p(x+w*.1f,y-h*.48f)},shade(c,-8));
    m.line(l.x,l.y,f.x,f.y,.8f,shade(c,-35));
    if(ore){
        const SDL_Color gold{234,178,74,255};
        m.poly({p(x-w*.35f,y-h*.56f),p(x+w*.2f,y-h*.78f),p(x+w*.32f,y-h*.64f),p(x-w*.16f,y-h*.39f)},gold);
        m.diamond(x+w*.45f,y-h*.28f,1.6f,1.0f,shade(gold,31));
    }else m.line(a.x,a.y,b.x,b.y,1,shade(c,31));
}
inline void crate(Mesh& m,float x,float y,float w,float d,float h,SDL_Color top){
    const SDL_Color wood{145,99,52,255};
    m.block(x,y,w,d,h,wood,top);
    m.line(x-w,y-h+1,x,y+d-h+1,1.2f,{219,178,112,255});
    m.line(x-w*.42f,y-h+d*.58f,x-w*.42f,y+d*.58f,1.3f,{77,56,39,255});
    m.line(x+w*.48f,y-h+d*.52f,x+w*.48f,y+d*.52f,1.3f,{94,64,39,255});
    m.line(x-w,y-2,x,y+d-2,1,{81,56,35,255});
}
inline void node(Mesh& m,unsigned kind,float x,float y,SDL_Color accent,int remaining=260){
    const float fraction=std::clamp(remaining/200.f,.25f,1.f);
    shadow(m,x,y,17,7);
    if(kind==0){
        // Broad-leaved woodland, exposed trunk and undergrowth.
        const SDL_Color leaf=mix({54,92,50,255},accent,.34f),wood{116,79,44,255};
        const int count=fraction>.40f?3:2;
        const std::array<SDL_FPoint,3> positions{{p(x+6,y-4),p(x-7,y-1),p(x+1,y+4)}};
        for(int i=0;i<count;++i){
            auto q=positions[i];const float h=i==1?31:26;
            m.line(q.x,q.y,q.x-1,q.y-h,4,shade(wood,-20));
            m.line(q.x-1,q.y-3,q.x-2,q.y-h+1,1.4f,shade(wood,35));
            m.line(q.x,q.y-h*.46f,q.x+6,q.y-h*.72f,2,wood);
            foliage(m,q.x,q.y-h+5,i==1?11:10,12,shade(leaf,i*5));
        }
        tuft(m,x-12,y+5,5,shade(leaf,24));tuft(m,x+11,y+5,4,leaf);
    }else if(kind==1||kind==2){
        const SDL_Color stone=kind==1?SDL_Color{143,125,92,255}:SDL_Color{144,153,151,255};
        rock(m,x-7,y-2,8,17,stone,kind==1);
        rock(m,x+6,y-4,8,21,shade(stone,-7),kind==1);
        if(fraction>.35f)rock(m,x+1,y+3,9,13,shade(stone,9),kind==1);
        m.diamond(x-9,y+4,3,1,shade(stone,18));m.diamond(x+11,y+4,2.5f,1,shade(stone,-11));
    }else{
        // A small supply cache: sacks, marked wooden crates and fabric.
        crate(m,x-7,y-3,8,4,10,{191,145,79,255});
        crate(m,x+7,y,8,4,12,{165,116,69,255});
        oval(m,x-1,y+3,5,3,{200,176,121,255});
        oval(m,x-1,y,5,5,{187,160,108,255});
        m.rect(x-2,y-5,2,2,{106,75,43,255});
        m.line(x-11,y-9,x-4,y-5,2,shade(accent,12));
    }
}
inline void foot(Mesh& m,float x,float y,bool selected){
    shadow(m,x,y,20,8);
    if(selected){
        m.diamond(x,y,21,10,{235,209,111,255});
        m.diamond(x,y,18,8,{116,116,81,255});
    }
}
inline void masonry(Mesh& m,float x,float y,float w,float depth,float h,SDL_Color stone){
    m.block(x,y,w,depth,h,stone,shade(stone,20));
    const auto mortar=shade(stone,-28);
    for(int row=1;float(row)*6<h;row++){
        const float yy=y-h+row*6;
        m.line(x-w,yy,x,yy+depth,.7f,mortar);m.line(x,yy+depth,x+w,yy,.7f,shade(mortar,-11));
        float u=.25f+.5f*float(row%2);
        m.line(x-w+w*u,yy+depth*u,x-w+w*u,yy+depth*u+4,.7f,mortar);
        m.line(x+w*u,yy+depth*(1-u),x+w*u,yy+depth*(1-u)+4,.7f,shade(mortar,-13));
    }
    m.line(x-w,y-h,x-w,y,1,shade(stone,22));
}
inline void arch(Mesh& m,float x,float y,float w,float h,SDL_Color trim){
    // A shaded arch and threshold; front-facing entrance projected as a small silhouette.
    m.poly({p(x-w*.58f,y),p(x-w*.58f,y-h*.68f),p(x-w*.33f,y-h),p(x+w*.3f,y-h),
        p(x+w*.58f,y-h*.68f),p(x+w*.58f,y)},trim);
    m.poly({p(x-w*.4f,y),p(x-w*.4f,y-h*.63f),p(x-w*.18f,y-h*.83f),
        p(x+w*.18f,y-h*.83f),p(x+w*.4f,y-h*.63f),p(x+w*.4f,y)},{58,44,35,255});
    m.line(x-w*.55f,y,x+w*.58f,y+1,1.3f,shade(trim,18));
}
inline void roof(Mesh& m,float x,float y,float w,float d,float h,SDL_Color c){
    const auto a=p(x-w,y),b=p(x,y+d),r=p(x+w,y),back=p(x,y-d),peak=p(x,y-h);
    m.tri(back,a,peak,shade(c,18));m.tri(a,b,peak,c);m.tri(b,r,peak,shade(c,-24));m.tri(r,back,peak,shade(c,-5));
    m.line(a.x,a.y,b.x,b.y,1.6f,shade(c,-39));m.line(b.x,b.y,r.x,r.y,1.6f,shade(c,-43));
    for(int i=1;i<3;++i){
        const float t=i/3.f;
        m.line(a.x*(1-t)+peak.x*t,a.y*(1-t)+peak.y*t,b.x*(1-t)+peak.x*t,b.y*(1-t)+peak.y*t,.8f,shade(c,17));
        m.line(b.x*(1-t)+peak.x*t,b.y*(1-t)+peak.y*t,r.x*(1-t)+peak.x*t,r.y*(1-t)+peak.y*t,.8f,shade(c,-11));
    }
}
inline void flag(Mesh& m,float x,float y,SDL_Color accent,std::uint64_t tick){
    const float wave=float(int((tick/4)%4)-1);
    m.line(x,y,x,y-15,1.2f,{113,76,42,255});
    m.poly({p(x,y-15),p(x+8,y-13+wave),p(x+7,y-9),p(x,y-7)},accent);
    m.line(x+1,y-14,x+6,y-13+wave,.8f,shade(accent,35));
}
inline void building(Mesh& m,const Building& b,float x,float y,SDL_Color accent,bool selected,std::uint64_t tick=0){
    const SDL_Color stone{195,170,123,255},wood{146,102,62,255},trim{225,198,144,255},dark{70,51,36,255};
    const auto cloth=mix(accent,{122,111,71,255},.22f);
    foot(m,x,y,selected);
    if(!b.complete()){
        const float progress=float(b.work)/std::max(1,spec(b.kind).work);
        m.diamond(x,y,17,8,{153,124,80,255});
        masonry(m,x,y-1,15,7,4+11*progress,stone);
        // Uprights, cross bracing and exposed materials at the construction site.
        for(auto q:std::array<SDL_FPoint,4>{{p(x-15,y-1),p(x+15,y-1),p(x,y+6),p(x,y-8)}}){
            m.line(q.x,q.y,q.x,q.y-23,2.2f,wood);
            m.line(q.x+1,q.y,q.x+1,q.y-22,.7f,shade(wood,42));
        }
        m.line(x-15,y-24,x,y-17,2,wood);m.line(x+15,y-24,x,y-17,2,wood);
        m.line(x-15,y-4,x,y-17,1.2f,shade(wood,-9));m.line(x+15,y-4,x,y-17,1.2f,shade(wood,-9));
        m.line(x-15,y-23,x+15,y-23,1.5f,cloth);crate(m,x+9,y+1,4,2,3,trim);
        return;
    }
    switch(b.kind){
        case BuildingKind::Core: {
            // Frontier council hall: stepped foundation, ringed upper chamber,
            // tiled polygon roof, colored heraldry and stairs.
            masonry(m,x,y+1,19,9,5,shade(stone,-14));
            masonry(m,x,y-5,16,8,24,stone);
            arch(m,x-5,y+1,9,15,trim);
            arch(m,x+9,y-3,4,8,shade(stone,8));
            m.line(x-16,y-21,x,y-13,2.3f,cloth);
            m.line(x,y-13,x+16,y-21,2.3f,shade(cloth,-15));
            masonry(m,x,y-29,11,5,7,shade(stone,5));
            roof(m,x,y-35,13,6,11,mix(cloth,{127,94,52,255},.28f));
            flag(m,x,y-40,accent,tick);
            for(int i=0;i<3;++i)m.line(x-10+i*2,y+4+i,x+i*2,y+7+i,1.4f,shade(stone,12-i*4));
            break;
        }
        case BuildingKind::Habitat:
            masonry(m,x,y,14,7,17,stone);
            roof(m,x,y-17,17,8,17,{153,91,58,255});
            arch(m,x-5,y+1,7,12,trim);
            m.rect(x+6,y-10,4,5,dark);m.rect(x+7,y-9,2,3,{234,181,92,255});
            m.line(x-13,y-16,x-13,y-1,1.5f,wood);m.line(x+13,y-16,x+13,y-1,1.5f,wood);
            flag(m,x+8,y-20,accent,tick);break;
        case BuildingKind::Depot:
            m.block(x,y,17,8,4,wood,trim);
            crate(m,x-8,y-1,7,4,10,{181,132,71,255});
            crate(m,x+5,y,7,4,9,{190,157,106,255});
            for(auto q:std::array<SDL_FPoint,4>{{p(x-16,y-2),p(x+16,y-2),p(x,y+5),p(x,y-9)}})
                m.line(q.x,q.y,q.x,q.y-21,2.5f,wood);
            roof(m,x,y-21,18,9,12,cloth);
            m.line(x-16,y-20,x,y-12,1.8f,trim);
            break;
        case BuildingKind::Garden:
            m.diamond(x,y,18,9,{113,77,46,255});
            for(int i=-2;i<=2;++i){
                const float q=float(i);
                m.line(x+q*4-7,y+q*2-3,x+q*4+7,y+q*2+3,1.2f,{172,131,76,255});
                tuft(m,x+q*4-4,y+q*2-1,5,{119,164,62,255});
                tuft(m,x+q*4+3,y+q*2+3,5,{155,188,75,255});
            }
            m.line(x-18,y,x,y+9,1.1f,wood);m.line(x,y+9,x+18,y,1.1f,wood);break;
        case BuildingKind::Yard:
            m.diamond(x,y,18,9,{155,130,89,255});
            masonry(m,x-7,y-5,9,4,17,stone);
            roof(m,x-7,y-22,10,5,10,{158,96,55,255});
            arch(m,x-10,y-4,5,8,trim);
            for(int i=0;i<3;++i)m.line(x+3+i*5,y+3+i*2,x+3+i*5,y-7+i*2,2,wood);
            m.line(x+3,y-5,x+13,y-1,1.6f,wood);
            m.line(x+12,y,x+12,y-16,2,wood);
            oval(m,x+12,y-17,5,6,{187,142,73,255});oval(m,x+12,y-17,2.7f,3.5f,cloth);
            flag(m,x+14,y-19,accent,tick);break;
        case BuildingKind::MachineShop:
            masonry(m,x,y,17,8,20,stone);
            roof(m,x-4,y-20,14,7,15,{123,96,75,255});
            masonry(m,x+9,y-10,4,3,33,shade(stone,-32));
            m.block(x+9,y-43,5,3,3,wood,dark);
            arch(m,x-8,y+1,9,15,trim);
            oval(m,x-8,y-6,3.5f,5,{232,138,48,255});
            oval(m,x-8,y-4,2,2.5f,{255,210,103,255});
            crate(m,x+8,y+2,5,3,7,trim);flag(m,x-15,y-14,accent,tick);
            break;
        case BuildingKind::Tower:
            masonry(m,x,y,12,6,39,stone);
            m.block(x,y-38,16,7,5,wood,trim);
            masonry(m,x,y-43,13,6,7,shade(stone,-8));
            roof(m,x,y-50,15,7,9,cloth);
            m.rect(x-3,y-23,5,11,dark);m.rect(x-2,y-22,1,9,trim);
            arch(m,x-5,y+1,5,9,trim);
            flag(m,x,y-48,accent,tick);break;
        case BuildingKind::Exchange:
            m.block(x,y,17,8,5,wood,trim);
            for(float dx:{-15.f,15.f})m.line(x+dx,y-1,x+dx,y-26,2.5f,wood);
            roof(m,x,y-27,18,9,9,{181,138,75,255});
            crate(m,x-8,y-1,6,3,8,{182,124,70,255});
            crate(m,x+6,y,7,3,10,{136,151,106,255});
            m.rect(x-3,y-18,6,4,trim);m.line(x-3,y-14,x+3,y-14,1.5f,cloth);
            flag(m,x+11,y-30,accent,tick);
            if(b.cooldown>0)m.line(x-12,y-36,x-12+24.f*b.cooldown/Match::tradeCooldown,y-36,2,{235,193,103,255});
            break;
        case BuildingKind::Clinic:
            masonry(m,x,y,16,8,20,shade(stone,22));
            roof(m,x,y-20,18,9,13,{83,147,135,255});
            arch(m,x-6,y+1,8,12,trim);
            m.rect(x+5,y-13,8,8,{220,230,198,255});
            m.rect(x+8,y-12,2,6,{47,110,96,255});m.rect(x+6,y-10,6,2,{47,110,96,255});
            flag(m,x+12,y-25,accent,tick);
            if(b.cooldown>Match::clinicCooldown-6){
                float yy=y-38-float(Match::clinicCooldown-b.cooldown);
                m.rect(x-1,yy-4,2,8,{128,226,172,255});m.rect(x-4,yy-1,8,2,{128,226,172,255});
            }
            break;
        case BuildingKind::Barrier:
            masonry(m,x,y,18,5,12,shade(stone,-6));
            masonry(m,x-12,y-1,5,3,19,stone);
            masonry(m,x+12,y-1,5,3,19,stone);
            m.diamond(x-12,y-20,6,3,trim);m.diamond(x+12,y-20,6,3,trim);
            m.line(x-10,y-13,x+10,y-13,2,cloth);break;
    }
}
enum class Facing { Auto, DownRight, DownLeft, UpLeft, UpRight };
inline Facing facingFor(float dx,float dy){
    if(std::abs(dx)+std::abs(dy)<.0001f)return Facing::Auto;
    if(std::abs(dx)>=std::abs(dy))return dx>=0?Facing::DownRight:Facing::UpLeft;
    return dy>=0?Facing::DownLeft:Facing::UpRight;
}
inline bool rear(Facing face){return face==Facing::UpLeft||face==Facing::UpRight;}
inline float side(Facing face){return face==Facing::DownLeft||face==Facing::UpLeft?-1.f:1.f;}
inline void unit(Mesh& m,const Unit& u,float x,float y,SDL_Color accent,bool selected,std::uint64_t tick,Facing face=Facing::Auto,bool working=false){
    const SDL_Color dark{51,48,37,255},metal{170,168,145,255},wood{132,87,46,255},skin{203,160,112,255};
    const bool moving=u.next<u.route.size()&&u.order!=Order::Idle;
    if(face==Facing::Auto&&moving){
        const auto c=u.route[u.next];face=facingFor(c.x-u.x,c.y-u.y);
    }
    if(face==Facing::Auto)face=u.owner==0?Facing::DownRight:Facing::DownLeft;
    const float f=side(face);const bool back=rear(face);
    const int phase=int((tick/2+u.id)%8);
    constexpr float gait[]{0,2,4,2,0,-2,-4,-2};
    const float stride=moving?gait[phase]:0,bob=moving?float((phase%4)==2):0;
    shadow(m,x,y,12,5);
    if(selected){
        m.diamond(x,y+1,14,7,{240,211,113,255});
        m.diamond(x,y+1,10,5,{104,105,69,255});
    }
    if(u.kind==UnitKind::Rover||u.kind==UnitKind::Ram){
        const float w=u.kind==UnitKind::Ram?15:12;
        // Hand-built wheeled expedition equipment: hubs, timber grain,
        // armored panels and a visible crew cap / counterweight.
        for(float k:{-1.f,1.f}){
            oval(m,x+k*(w-5),y+1,5,6,dark);
            oval(m,x+k*(w-5),y+1,3,4,wood);
            const float center=x+k*(w-5);
            // Spokes are rotated by the walk phase; no movement means no wheel spin.
            for(unsigned i=0;i<4;++i){
                const float angle=(float(i)*1.570796f)+(moving?float(phase)*.39f:0.f);
                m.line(center,y+1,center+std::cos(angle)*2.8f,y+1+std::sin(angle)*3.7f,.8f,shade(wood,36));
            }
            oval(m,center,y+1,1.5f,1.5f,metal);
        }
        m.block(x,y-4-bob,w,5,7,wood,shade(wood,31));
        for(int i=-1;i<=1;++i)m.line(x+i*5,y-11,x+i*5,y-1,1,shade(wood,-30));
        if(u.kind==UnitKind::Ram){
            m.block(x,y-11,11,5,9,wood,accent);
            const float recoil=u.flash?float(u.flash)*.6f:0;
            m.line(x-f*(6+recoil),y-22,x+f*(14-recoil),y-(back?25:15),5,wood);
            m.line(x+f*(9-recoil),y-(back?23:17),x+f*(16-recoil),y-(back?26:14),4,metal);
            m.diamond(x,y-24,5,3,shade(accent,20));
        }else{
            m.block(x,y-11,8,4,7,wood,accent);
            m.diamond(x,y-22,5,3,metal);m.line(x,y-19,x+f*13,y-(back?25:14),3,metal);
            m.line(x-f*8,y-12,x+f*8,y-6,1.3f,shade(accent,28));
        }
        return;
    }
    const float hip=y-11-bob;
    m.line(x-2,hip,x-3+stride,y-3,3.5f,{91,72,47,255});
    m.line(x+2,hip,x+3-stride,y-2,3.5f,{112,88,52,255});
    m.line(x-3+stride,y-3,x-3+stride+f*3,y-1,3,dark);
    m.line(x+3-stride,y-2,x+3-stride+f*3,y,3,dark);
    // Tunic with lit edge, belt and visible arms.
    const auto tunic=mix(accent,{136,119,75,255},back?.42f:.25f);
    m.poly({p(x-6,y-24-bob),p(x+5,y-25-bob),p(x+6,y-14-bob),p(x+3,y-8-bob),p(x-5,y-9-bob)},tunic);
    m.poly({p(x-6,y-24-bob),p(x-2,y-23-bob),p(x-2,y-9-bob),p(x-5,y-9-bob)},shade(tunic,23));
    m.line(x-5,y-14-bob,x+5,y-14-bob,2,dark);
    if(back)m.line(x-f*4,y-24-bob,x+f*4,y-10-bob,2.3f,shade(wood,13));
    else m.rect(x-1,y-15-bob,2.4f,2.4f,{225,183,92,255});
    oval(m,x+f,y-28-bob,4.3f,5.1f,skin);
    if(back)oval(m,x+f,y-29-bob,3.6f,3.7f,shade(wood,-25));
    else{
        m.line(x-f*1.7f,y-29-bob,x+f*3,y-29-bob,.8f,shade(skin,18));
        m.rect(x+f*2-.8f,y-28-bob,1.4f,1.2f,dark);
    }
    if(u.kind==UnitKind::Crew){
        // Cloth head wrap, shoulder satchel; work swing reflects the
        // active simulation work at a reachable target rather than a queued order.
        m.poly({p(x-5,y-30-bob),p(x-3,y-34-bob),p(x+4,y-34-bob),p(x+5,y-30-bob)},shade(tunic,31));
        m.line(x-5,y-30-bob,x+5,y-30-bob,1.5f,dark);
        const float swing=working&&!moving?float(int((tick/2)%6)-2):stride*.35f;
        m.line(x-f*4,y-23-bob,x-f*8,y-15-bob+swing,3.6f,skin);
        m.line(x+f*4,y-23-bob,x+f*7,y-16-bob-swing,3.5f,skin);
        if(u.cargo>0){
            oval(m,x-f*6,y-19-bob,4,6,{168,139,86,255});m.line(x-f*8,y-24-bob,x-f*4,y-24-bob,1.4f,dark);
        }
        if(working||u.cargo==0){
            m.line(x+f*7,y-16-bob-swing,x+f*12,y-8-bob-swing*2,2.2f,wood);
            m.line(x+f*10,y-9-bob-swing*2,x+f*14,y-12-bob-swing*2,2.3f,metal);
        }
    }else{
        m.poly({p(x-5,y-29-bob),p(x-4,y-34-bob),p(x,y-36-bob),p(x+4,y-34-bob),p(x+5,y-29-bob)},metal);
        m.line(x-4,y-30-bob,x+4,y-30-bob,1.3f,dark);
        m.line(x-f*4,y-23-bob,x-f*7,y-16-bob,3.7f,skin);
        const float strike=u.flash?float(u.flash)*.75f:0.f;
        m.line(x+f*4,y-23-bob,x+f*(7+strike),y-16-bob-strike,3.7f,skin);
        if(u.kind==UnitKind::Guard){
            oval(m,x-f*7,y-16-bob,5.2f,7.4f,shade(metal,-20));
            oval(m,x-f*7,y-16-bob,4,6,shade(tunic,-12));
            m.diamond(x-f*7,y-16-bob,2.4f,2.6f,shade(metal,35));
            m.line(x+f*6,y-15-bob-strike,x+f*(12+strike),y-11-bob-strike,2.3f,metal);
            m.line(x+f*5,y-14-bob-strike,x+f*8,y-17-bob-strike,1.5f,wood);
        }else{
            // Curved bow composed of independent wooden limbs and bowstring.
            const float bx=x+f*(9+strike);
            m.line(bx-f*2,y-25-bob,bx+f*3,y-20-bob,1.8f,wood);
            m.line(bx+f*3,y-20-bob,bx+f*3,y-13-bob,1.8f,wood);
            m.line(bx+f*3,y-13-bob,bx-f*2,y-8-bob,1.8f,wood);
            m.line(bx-f*2,y-25-bob,bx-f*2,y-8-bob,.7f,shade(metal,35));
            if(u.flash)m.line(bx-f*4,y-17-bob,bx+f*7,y-17-bob,1.3f,shade(metal,35));
        }
    }
}
inline void impact(Mesh& m,float x,float y,unsigned strength,SDL_Color accent){
    const float r=2.f+float(std::min(strength,6u))*.7f;
    const auto light=mix(accent,{255,245,168,255},.65f);
    for(int i=0;i<5;++i){
        const float a=float(i)*1.256637f;
        const float dx=std::cos(a)*r,dy=std::sin(a)*r*.8f;
        m.line(x+dx*.42f,y+dy*.42f,x+dx,y+dy,1.3f,light);
    }
    m.diamond(x,y,2.2f,1.7f,{255,235,153,255});
}
// For fog-safe display, check both actual endpoints. The helper is used for
// every effect, including lethal events whose target no longer exists.
template<class Visible>bool visibleStrike(const StrikeEffect& e,std::uint64_t now,Visible visible){
    return now>=e.tick&&now-e.tick<e.lifetime()&&visible(e.x,e.y)&&visible(e.tx,e.ty);
}
inline void strikeEffect(Mesh& m,const StrikeEffect& e,std::uint64_t now,
                         SDL_FPoint from,SDL_FPoint to,SDL_Color accent){
    if(now<e.tick||now-e.tick>=e.lifetime())return;
    const unsigned age=unsigned(now-e.tick);
    to.y-=e.structure?13.f:9.f;
    const float fade=1.f-float(age)/e.lifetime();
    const auto warm=mix({100,101,96,255},mix(accent,{255,235,150,255},.65f),fade);
    if(age<5){
        const float height=e.kind==StrikeKind::Tower?48.f:e.kind==StrikeKind::Siege?19.f:21.f;
        if(e.kind!=StrikeKind::Melee){
            from.y-=height;
            const float progress=float(age+1)/5;
            // A stylized impact streak, not a new simulated projectile.
            auto a=p(from.x+(to.x-from.x)*std::max(0.f,progress-.55f),
                     from.y+(to.y-from.y)*std::max(0.f,progress-.55f));
            const auto b=p(from.x+(to.x-from.x)*progress,from.y+(to.y-from.y)*progress);
            m.line(a.x,a.y,b.x,b.y,e.kind==StrikeKind::Siege?2.5f:1.4f,warm);
        }else{
            const float f=to.x>=from.x?1.f:-1.f;
            m.line(to.x-f*7,to.y-5,to.x,to.y-9,1.5f,warm);
            m.line(to.x,to.y-9,to.x+f*6,to.y-4,1.5f,warm);
        }
        impact(m,to.x,to.y,std::max(1u,6-age),accent);
    }
    if(age>=5&&age<8&&!e.lethal&&e.kind!=StrikeKind::Siege)impact(m,to.x,to.y,8-age,warm);
    if(e.kind==StrikeKind::Siege||e.lethal){
        const unsigned count=e.lethal?8:5;
        for(unsigned i=0;i<count;++i){
            const unsigned seed=hash(e.source,e.target,i);
            const float angle=float(i)*6.2831853f/count;
            const float spread=3.f+float(age)*(e.lethal?1.2f:.8f);
            const float x=to.x+std::cos(angle)*spread;
            const float y=to.y+std::sin(angle)*spread*.5f-float(age)*.4f;
            const float size=1+float(seed%3)*fade;
            m.diamond(x,y,size,size*.55f,mix({86,94,89,255},warm,fade));
        }
    }
}

}
