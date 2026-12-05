#pragma once
#include "rts_match.h"
#include <string>

namespace aoe::rts {
struct ControlGroups {
    static constexpr unsigned count=3;
    std::array<std::vector<Id>,count> groups;
    void clear(){for(auto& group:groups)group.clear();}
    static std::vector<Id> live(const Match& m,int owner,const std::vector<Id>& ids){
        std::vector<Id> result;
        for(auto id:ids)if(const auto* u=m.unit(id);u&&u->owner==owner&&
            std::find(result.begin(),result.end(),id)==result.end())result.push_back(id);
        return result;
    }
    bool assign(const Match& m,int owner,unsigned slot,const std::vector<Id>& ids){
        if(slot>=count)return false;
        auto selected=live(m,owner,ids);
        if(selected.empty())return false;
        groups[slot]=std::move(selected);return true;
    }
    std::vector<Id> recall(const Match& m,int owner,unsigned slot){
        if(slot>=count)return {};
        groups[slot]=live(m,owner,groups[slot]);return groups[slot];
    }
};
inline std::string groupRecallLabel(unsigned slot,std::size_t count){
    return "Chọn đội "+std::to_string(slot+1)+" ("+std::to_string(count)+")";
}
inline Id nextIdleCrew(const Match& m,int owner,Id after){
    Id first=0,next=0;
    for(const auto& u:m.units)if(u.owner==owner&&u.hp>0&&u.kind==UnitKind::Crew&&u.order==Order::Idle){
        if(!first||u.id<first)first=u.id;
        if(u.id>after&&(!next||u.id<next))next=u.id;
    }
    return next?next:first;
}
}
