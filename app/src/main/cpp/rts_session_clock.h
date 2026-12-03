#pragma once
#include <algorithm>
#include <cstdint>

namespace aoe::rts {
// System suspension is transient and independent of the player's pause
// setting. SDL may deliver focus and app-lifecycle events in either order.
enum class SessionEvent { Background, Foreground, FocusLost, FocusGained };

class SessionClock {
    bool background_=false,unfocused_=false;
    std::uint32_t lastTick_=0;
    float accumulator_=0;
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
    void frame(std::uint32_t now,bool blocked){
        if(suspended()||blocked){rebase(now);return;}
        accumulator_+=std::min(.25f,(now-lastTick_)/1000.f);
        lastTick_=now;
    }
    bool consume(float step){
        if(suspended()||accumulator_<step)return false;
        accumulator_-=step;return true;
    }
};
}
