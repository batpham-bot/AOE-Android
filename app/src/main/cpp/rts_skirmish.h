#pragma once
#include "pathfinding.h"

namespace aoe::rts {
inline constexpr unsigned defaultMapCode=1,maxMapCode=999;
inline constexpr int skirmishColumns=48,skirmishRows=32;

inline constexpr Cell mirrorSkirmish(Cell p){
    return {skirmishColumns-1-p.x,p.y};
}

// Fixed integer mixer so a map code has the same meaning on every build ABI.
inline constexpr std::uint32_t skirmishNoise(unsigned code,unsigned salt){
    std::uint32_t value=code+0x9e3779b9u*(salt+1);
    value=(value^(value>>16))*0x85ebca6bu;
    value=(value^(value>>13))*0xc2b2ae35u;
    return value^(value>>16);
}
inline bool skirmishWater(unsigned code,Cell p){
    if(p.x<0||p.x>=skirmishColumns||p.y<0||p.y>=skirmishRows)return false;
    const int x=std::min(p.x,mirrorSkirmish(p).x);
    if(x>=20){
        const auto shape=skirmishNoise(code,0);
        const int north=6+int(shape%5);
        const int south=21+int((shape>>8)%5);
        // At least four tiles of river outside two five-tile land bridges.
        const int bank=20+int((shape>>(16+2*(p.y/8)))%3);
        return x>=bank&&std::abs(p.y-north)>2&&std::abs(p.y-south)>2;
    }
    if(x>13||(p.y>8&&p.y<23))return false;
    const auto shape=skirmishNoise(code,p.y<=8?1:2);
    const int centerX=5+int(shape%6);
    const int centerY=p.y<=8?4+int((shape>>8)%3):25+int((shape>>8)%3);
    return std::abs(x-centerX)+2*std::abs(p.y-centerY)<=5+int((shape>>16)%2);
}

struct SkirmishResource {
    Cell origin,extent;
    unsigned kind;
    int amount;
};
// Disjoint placement areas safely away from the water and starting units.
// The first six sites supply the opening. The outer sites reward expansion.
inline constexpr SkirmishResource skirmishResources[]={
    {{4,11},{3,2},0,250},{{9,11},{2,2},0,230},
    {{4,18},{3,2},3,250},{{9,18},{2,2},3,230},
    {{11,14},{1,2},2,240},{{11,16},{1,2},1,240},
    {{15,5},{3,3},1,260},{{16,12},{3,3},0,260},
    {{16,18},{3,3},2,260},{{15,24},{3,3},3,260}
};
}
