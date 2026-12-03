#pragma once
#include "rts_groups.h"

namespace aoe::rts::army_ui {
struct TypeSummary {
    int count=0,selected=0,wounded=0,idle=0,hp=0,maxHp=0;
};
inline bool wounded(const Unit& u){return u.hp*2<=spec(u.kind).hp;}
inline std::array<TypeSummary,unitSpecs.size()> summarize(const Match& m,int owner,const std::vector<Id>& selection){
    std::array<TypeSummary,unitSpecs.size()> result{};
    for(const auto& u:m.units)if(u.hp>0&&u.owner==owner){
        auto& row=result[static_cast<unsigned>(u.kind)];
        ++row.count;row.selected+=std::find(selection.begin(),selection.end(),u.id)!=selection.end();
        row.wounded+=wounded(u);row.idle+=u.order==Order::Idle;
        row.hp+=u.hp;row.maxHp+=spec(u.kind).hp;
    }
    return result;
}
inline std::vector<Id> byKind(const Match& m,int owner,UnitKind kind){
    std::vector<Id> ids;
    for(const auto& u:m.units)if(u.hp>0&&u.owner==owner&&u.kind==kind)ids.push_back(u.id);
    return ids;
}
inline std::vector<Id> combat(const Match& m,int owner,bool woundedOnly=false){
    std::vector<Id> ids;
    for(const auto& u:m.units)if(u.hp>0&&u.owner==owner&&u.kind!=UnitKind::Crew&&(!woundedOnly||wounded(u)))ids.push_back(u.id);
    return ids;
}
inline std::vector<Id> selectedCombat(const Match& m,int owner,const std::vector<Id>& selection){
    auto ids=ControlGroups::live(m,owner,selection);
    ids.erase(std::remove_if(ids.begin(),ids.end(),[&](Id id){return m.unit(id)->kind==UnitKind::Crew;}),ids.end());
    return ids;
}
inline int applyStance(Match& m,int owner,const std::vector<Id>& selection,Stance stance){
    int changed=0;
    for(auto id:selectedCombat(m,owner,selection))if(m.setStance(owner,id,stance)==Result::Ok)++changed;
    return changed;
}
inline bool allStance(const Match& m,int owner,const std::vector<Id>& selection,Stance stance){
    const auto ids=selectedCombat(m,owner,selection);
    return !ids.empty()&&std::all_of(ids.begin(),ids.end(),[&](Id id){return m.unit(id)->stance==stance;});
}
inline Result retreat(Match& m,int owner,const std::vector<Id>& selection){
    const auto ids=selectedCombat(m,owner,selection);
    if(ids.empty())return Result::NoSelection;
    const auto* home=m.building(m.core(owner));
    return home?m.moveGroup(ids,home->cell):Result::NoProducer;
}
}
