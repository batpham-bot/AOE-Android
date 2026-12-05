#pragma once
#include "rts_match.h"

namespace aoe::rts::construction_ui {
struct Support {
    Result result=Result::Invalid;
    int assigned=0,slots=0,idle=0,sent=0;
};
inline Support inspect(const Match& m,int owner,Id target){
    Support r;
    const auto* b=m.building(target);
    if(!b||b->owner!=owner)return r;
    if(b->complete()&&b->hp>=spec(b->kind).hp)return r;
    for(auto p:Match::neighbors(b->cell))if(!m.blocked(p))++r.slots;
    for(const auto& u:m.units)if(u.hp>0&&u.owner==owner&&u.kind==UnitKind::Crew){
        if(u.order==Order::Idle)++r.idle;
        if(u.target==target&&(u.order==Order::Build||u.order==Order::Repair))++r.assigned;
    }
    if(b->complete()&&m.teams[owner].stock[0]<=0)r.result=Result::NoFunds;
    else if(r.slots<=r.assigned)r.result=Result::Blocked;
    else if(!r.idle)r.result=Result::NoSelection;
    else r.result=Result::Ok;
    return r;
}
inline Support sendIdle(Match& m,int owner,Id target){
    auto r=inspect(m,owner,target);
    if(r.result!=Result::Ok)return r;
    const auto* b=m.building(target);
    struct Candidate {Id id;std::size_t distance;};
    std::vector<Candidate> candidates;
    for(const auto& u:m.units)if(u.hp>0&&u.owner==owner&&u.kind==UnitKind::Crew&&u.order==Order::Idle){
        auto p=m.path(u,b->cell,true,false);
        if(!p.empty())candidates.push_back({u.id,p.size()});
    }
    while(!candidates.empty()&&r.sent+r.assigned<r.slots){
        const auto next=std::min_element(candidates.begin(),candidates.end(),[](auto a,auto b){
            return a.distance==b.distance?a.id<b.id:a.distance<b.distance;
        });
        if(m.workAt(next->id,target)==Result::Ok)++r.sent;
        *next=candidates.back();candidates.pop_back();
    }
    r.result=r.sent?Result::Ok:Result::Blocked;return r;
}
}
