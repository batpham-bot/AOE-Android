#pragma once
#include <vector>
#include <cstdint>
#include <cmath>
#include <algorithm>

namespace aoe::rts::audio {
inline constexpr int rate=22050;
enum class Cue { Accepted, Rejected, Strike, Completed, Victory, Defeat };
// Original non-musical, short feedback effects. No external media.
inline std::vector<std::int16_t> synthesize(Cue cue){
    int ms=95;double from=580,to=820,volume=.16;
    switch(cue){
        case Cue::Rejected:ms=120;from=290;to=130;break;
        case Cue::Strike:ms=80;from=180;to=60;volume=.10;break;
        case Cue::Completed:ms=180;from=410;to=970;break;
        case Cue::Victory:ms=360;from=390;to=1040;break;
        case Cue::Defeat:ms=300;from=350;to=90;break;
        default:break;
    }
    const int count=rate*ms/1000;
    std::vector<std::int16_t> samples(count);
    double phase=0;
    for(int i=0;i<count;++i){
        double t=double(i)/count;
        phase+=6.283185307179586*(from+(to-from)*t)/rate;
        double fade=std::min(1.,i/(rate*.008))*std::min(1.,(count-1-i)/(rate*.025));
        samples[i]=static_cast<std::int16_t>(32767*volume*fade*std::sin(phase));
    }
    return samples;
}
}
