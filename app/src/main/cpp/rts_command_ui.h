#pragma once
#include "rts_match.h"
#include <string>

namespace aoe::rts::command_ui {
// Read-only offers reuse the same engine rules as command submission.
struct Offer {
    Result result=Result::Ok;
    std::string detail;
    std::string explanation;
};
inline Offer basic(Result result){
    switch(result){
        case Result::Ok:return {result,"READY","READY"};
        case Result::NoFunds:return {result,"LOW STOCK","NOT ENOUGH RESOURCES"};
        case Result::NoCapacity:return {result,"POP FULL","POPULATION RESERVED - BUILD HABITATS"};
        case Result::NeedsTier:return {result,"NEED TIER","RESEARCH NEXT TIER FIRST"};
        case Result::QueueFull:return {result,"QUEUE FULL","PRODUCER QUEUE FULL"};
        case Result::NoProducer:return {result,"NO PRODUCER","NO COMPLETE PRODUCER"};
        case Result::NoSelection:return {result,"SELECT CREW","SELECT A CREW FIRST"};
        default:return {result,"UNAVAILABLE",resultText(result)};
    }
}
inline Offer construction(const Match& m,int owner,const std::vector<Id>& selection,BuildingKind kind){
    for(auto id:selection)if(const auto* u=m.unit(id);u&&u->owner==owner&&u->kind==UnitKind::Crew){
        auto result=basic(m.constructionPrerequisites(owner,kind));
        if(result.result==Result::NeedsTier)result.detail="NEED TIER "+std::to_string(spec(kind).tier);
        return result;
    }
    return basic(Result::NoSelection);
}
inline Offer training(const Match& m,int owner,UnitKind kind,Id producer){
    const auto check=m.trainingOffer(owner,kind,producer);
    auto info=basic(check.result);
    if(check.result==Result::Ok){
        const auto* b=m.building(check.producer);
        info.detail="QUEUE "+std::to_string(b->queue.size())+"/3";
        info.explanation=std::string("QUEUED AT ")+spec(b->kind).name;
    }else if(check.result==Result::NoProducer){
        auto name=std::string(spec(spec(kind).producer).name);
        if(producer){
            const auto* b=m.building(producer);
            if(b&&b->owner==owner&&b->kind==spec(kind).producer)
                info={check.result,"INCOMPLETE","FINISH "+name+" FIRST"};
            else info={check.result,"WRONG SITE","SELECT "+name+" TO TRAIN "+spec(kind).name};
        }else info={check.result,"NEED "+(name=="MACHINE SHOP"?std::string("SHOP"):name),"BUILD "+name+" FIRST"};
    }else if(check.result==Result::NeedsTier)info.detail="NEED TIER "+std::to_string(spec(kind).tier);
    return info;
}
inline Offer research(const Match& m,int owner,Research kind){
    const auto& t=m.teams[owner];
    auto result=basic(m.researchCheck(owner,kind));
    if(t.research!=Research::None){
        if(t.research==kind)return {result.result,"IN PROGRESS","RESEARCH ALREADY IN PROGRESS"};
        return {result.result,"TECH BUSY","WAIT FOR CURRENT RESEARCH"};
    }
    if(kind==Research::Tier&&t.tier>=3)return {result.result,"MAX TIER","HIGHEST TIER REACHED"};
    if(kind!=Research::None&&kind!=Research::Tier&&result.result==Result::NeedsTier&&t.tier>=3)
        return {result.result,"MAX LEVEL","HIGHEST LEVEL REACHED"};
    return result;
}
inline Offer rally(const Match& m,int owner,Id producer){
    const auto* b=m.building(producer);
    if(!b||b->owner!=owner||!b->complete()||!Match::producer(b->kind))
        return {Result::NoProducer,"SELECT SITE","SELECT A COMPLETE PRODUCER"};
    return {Result::Ok,b->hasRally?"RALLY SET":"READY","TAP RALLY DESTINATION"};
}
inline Offer cancel(const Match& m,int owner,Id producer){
    const auto* b=m.building(producer);
    if(!b||b->owner!=owner||!Match::producer(b->kind))
        return {Result::Invalid,"SELECT SITE","SELECT A PRODUCER"};
    if(b->queue.empty())return {Result::Invalid,"EMPTY QUEUE","NO JOB TO CANCEL"};
    return {Result::Ok,"REFUND LAST","CANCEL LAST JOB"};
}
inline std::vector<Id> producers(const Match& m,int owner){
    std::vector<Id> ids;
    for(const auto& b:m.buildings)if(b.hp>0&&b.owner==owner&&Match::producer(b.kind))ids.push_back(b.id);
    std::sort(ids.begin(),ids.end());
    return ids;
}
inline std::string jobLabel(const Building& b,std::size_t slot){
    if(slot>=b.queue.size())return "EMPTY";
    std::string label=spec(b.queue[slot]).name;
    if(slot==0)label+=b.trainRemaining>0?" "+std::to_string((b.trainRemaining+hz-1)/hz)+"S":" WAIT";
    return label;
}
}
