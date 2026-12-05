#pragma once
#include <algorithm>
#include <cstdint>
#include <cmath>
#include "rts_stats.h"

namespace aoe::rts {
// System suspension is transient and independent of the player's pause
// setting. SDL may deliver focus and app-lifecycle events in either order.
enum class SessionEvent { Background, Foreground, FocusLost, FocusGained };

class SessionClock {
    bool background_=false,unfocused_=false;
    std::uint32_t lastTick_=0;
    std::uint32_t accumulator_=0; // units of half a simulation millisecond
public:
    explicit SessionClock(std::uint32_t now):lastTick_(now){}
    bool suspended()const{return background_||unfocused_;}
    void rebase(std::uint32_t now){lastTick_=now;accumulator_=0;}
    // Return true only on entry into a suspension, for one save/audio stop
    // per interruption. Always discard the time gap and pending substep.
    bool lifecycle(SessionEvent event,std::uint32_t now){
        const bool wasSuspended=suspended();
        switch(event){
            case SessionEvent::Background:background_=true;break;
            case SessionEvent::Foreground:background_=false;break;
            case SessionEvent::FocusLost:unfocused_=true;break;
            case SessionEvent::FocusGained:unfocused_=false;break;
        }
        rebase(now);
        return !wasSuspended&&suspended();
    }
    void frame(std::uint32_t now,bool blocked,Speed speed=Speed::Normal){
        if(suspended()||blocked){rebase(now);return;}
        accumulator_+=std::min(250u,now-lastTick_)*speedFactor(speed);
        lastTick_=now;
    }
    bool consume(float step){
        if(suspended()||!std::isfinite(step)||step<=0||step>1.f)return false;
        const auto units=static_cast<std::uint32_t>(std::lround(step*2000.f));
        if(!units||accumulator_<units)return false;
        accumulator_-=units;return true;
    }
};
}
