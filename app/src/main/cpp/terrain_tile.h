#pragma once
#include "genie_resources.h"
#include <cstdlib>

namespace aoe::terrain {
// The simple flat renderer has a single diamond footprint. Matching width
// and height alone is insufficient: sloped frames can share those dimensions.
inline bool isFlatDiamond(const genie::SlpFrame& frame) {
    constexpr int width=65,height=33;
    if(frame.width!=width || frame.height!=height || frame.rgba.size()!=width*height*4)
        return false;
    for(int y=0;y<height;++y)for(int x=0;x<width;++x){
        const bool inside=std::abs(x-32)+2*std::abs(y-16)<=32;
        const auto alpha=frame.rgba[4*(y*width+x)+3];
        if(inside ? alpha!=255 : alpha!=0)return false;
    }
    return true;
}
} // namespace aoe::terrain
