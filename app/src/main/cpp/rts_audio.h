#pragma once
#include <vector>
#include <cstdint>
#include <cmath>
#include <algorithm>

namespace aoe::rts::audio {
inline constexpr int rate=22050;
enum class Cue { Accepted, Rejected, Strike, Completed, Victory, Defeat, Melee, Arrow, Siege, Tower };
inline constexpr bool combatCue(Cue c){return c==Cue::Strike||c==Cue::Melee||c==Cue::Arrow||c==Cue::Siege||c==Cue::Tower;}
// Original non-musical, short feedback effects. No external media.
inline std::vector<std::int16_t> synthesize(Cue cue){
    int ms=95;double from=580,to=820,volume=.16,noiseMix=0;
    switch(cue){
        case Cue::Rejected:ms=120;from=290;to=130;break;
        case Cue::Strike:ms=80;from=180;to=60;volume=.10;break;
        case Cue::Completed:ms=180;from=410;to=970;break;
        case Cue::Victory:ms=360;from=390;to=1040;break;
        case Cue::Defeat:ms=300;from=350;to=90;break;
        case Cue::Melee:ms=96;from=310;to=90;volume=.13;noiseMix=.48;break;
        case Cue::Arrow:ms=130;from=950;to=380;volume=.09;noiseMix=.32;break;
        case Cue::Siege:ms=195;from=130;to=44;volume=.155;noiseMix=.35;break;
        case Cue::Tower:ms=150;from=700;to=125;volume=.12;noiseMix=.24;break;
        default:break;
    }
    const int count=rate*ms/1000;
    std::vector<std::int16_t> samples(count);
    double phase=0,filtered=0;
    std::uint32_t random=0x127ac849u;
    for(int i=0;i<count;++i){
        double t=double(i)/count;
        phase+=6.283185307179586*(from+(to-from)*t)/rate;
        double fade=std::min(1.,i/(rate*.008))*std::min(1.,(count-1-i)/(rate*.025));
        double tone=std::sin(phase);
        if(noiseMix>0){
            random=random*1664525u+1013904223u;
            const double noise=double((random>>16)&65535u)/32767.5-1;
            const double smoothing=cue==Cue::Siege?.19:.65;
            filtered+=smoothing*(noise-filtered);
            const double envelope=(1-t)*(1-t);
            tone=(1-noiseMix)*tone+noiseMix*filtered;
            fade*=envelope;
        }
        samples[i]=static_cast<std::int16_t>(32767*volume*fade*tone);
    }
    return samples;
}
}
