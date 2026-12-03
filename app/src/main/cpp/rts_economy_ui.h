#pragma once
#include "rts_match.h"

namespace aoe::rts::economy_ui {
inline constexpr const char* resourceNames[]{"Gỗ","Kim loại","Đá","Tiếp tế"};
enum class Scope { Idle, Selected };
struct Resource {
    int stock=0,cargo=0,collectors=0,sites=0,remaining=0;
};
struct Summary {
    std::array<Resource,4> resources{};
    int crew=0,idle=0,building=0,other=0,returning=0;
};

// The overview reports only currently visible resource sites (not hidden map
// contents), stock and work orders belonging to the inspected team.
template<class Visible> bool known(const Match& m,int owner,int i,const Visible& visible){
    return m.harvestable(owner,i)&&visible(m.nodes[std::size_t(i)].cell);
}
inline int workNode(const Match& m,const Unit& u){
    const int n=u.order==Order::Gather?u.node:u.order==Order::Deliver?u.resumeNode:-1;
    return m.harvestable(u.owner,n)?n:-1;
}
template<class Visible> Summary summarize(const Match& m,int owner,const Visible& visible){
    Summary s;
    for(unsigned i=0;i<4;++i)s.resources[i].stock=m.teams[owner].stock[i];
    for(unsigned i=0;i<m.nodes.size();++i)if(known(m,owner,int(i),visible)){
        auto& r=s.resources[m.nodes[i].kind];++r.sites;r.remaining+=m.nodes[i].remaining;
    }
    for(const auto& u:m.units)if(u.owner==owner&&u.hp>0&&u.kind==UnitKind::Crew){
        ++s.crew;
        if(u.cargoKind>=0&&u.cargoKind<4)s.resources[unsigned(u.cargoKind)].cargo+=u.cargo;
        const int n=workNode(m,u);
        if(u.order==Order::Idle)++s.idle;
        else if(u.order==Order::Build||u.order==Order::Repair)++s.building;
        else if(n>=0&&m.nodes[n].kind<4)++s.resources[m.nodes[n].kind].collectors;
        else if(u.order==Order::Deliver)++s.returning;
        else ++s.other;
    }
    return s;
}
inline std::vector<Id> workers(const Match& m,int owner,Scope scope,const std::vector<Id>& selected){
    std::vector<Id> ids;
    for(const auto& u:m.units)if(u.owner==owner&&u.hp>0&&u.kind==UnitKind::Crew&&
        (scope==Scope::Idle?u.order==Order::Idle:std::find(selected.begin(),selected.end(),u.id)!=selected.end()))
        ids.push_back(u.id);
    std::sort(ids.begin(),ids.end());
    return ids;
}
struct DeliveryReport {int eligible=0,assigned=0;Result result=Result::NoSelection;};
inline DeliveryReport deliverSelectedTo(Match& m,int owner,const std::vector<Id>& selected,Id target){
    DeliveryReport report;
    for(auto id:workers(m,owner,Scope::Selected,selected)){
        const auto* u=m.unit(id);
        if(!u||u->cargo<=0)continue;
        ++report.eligible;
        // An explicit drop-off resumes an existing harvest task afterwards,
        // while workers carrying cargo from unrelated commands remain idle.
        const int resume=u->order==Order::Gather?u->node:u->order==Order::Deliver?u->resumeNode:-1;
        const auto result=m.deliverTo(id,target,resume);
        if(result==Result::Ok)++report.assigned;
        report.result=result;
    }
    if(report.assigned)report.result=Result::Ok;
    return report;
}
struct Assignment {int eligible=0,assigned=0,sites=0;};
// Use the normal gather/delivery rules; never generate resources, alter enemy
// units, or override an active worker unless the user explicitly chose it.
template<class Visible> Assignment assign(Match& m,int owner,Scope scope,const std::vector<Id>& selected,
                                         unsigned kind,const Visible& visible,std::size_t limit=60){
    Assignment report;
    if(kind>=4)return report;
    const auto ids=workers(m,owner,scope,selected);
    report.eligible=int(std::min(ids.size(),limit));
    std::vector<int> sites;
    for(unsigned i=0;i<m.nodes.size();++i)if(m.nodes[i].kind==kind&&known(m,owner,int(i),visible))sites.push_back(int(i));
    report.sites=int(sites.size());
    for(auto id:ids){
        if(report.assigned>=report.eligible)break;
        const auto* u=m.unit(id);if(!u)continue;
        struct Candidate {int index,score;};
        std::vector<Candidate> choices;
        for(int n:sites){
            const auto p=m.path(*u,m.nodes[n].cell,true,false);
            if(p.empty())continue; // no static route
            int busy=0;
            for(const auto& worker:m.units)if(worker.hp>0&&worker.owner==owner&&worker.id!=id&&workNode(m,worker)==n)++busy;
            // Prefer reachable free approaches and spread jobs between nearby
            // deposits. Fixed ID/index tie-breaks keep the choice deterministic.
            choices.push_back({n,int(p.size())+4*busy});
        }
        // Select the best remaining candidate without sorting the vector.
        // GCC 15's inlined insertion-sort path can emit -Wnonnull for an
        // empty vector; no sort is needed because the first accepted order wins.
        const auto better=[](auto a,auto b){return a.score==b.score?a.index<b.index:a.score<b.score;};
        while(!choices.empty()){
            const auto next=std::min_element(choices.begin(),choices.end(),better);
            const int n=next->index;
            if(workNode(m,*u)==n||m.gather(id,n)==Result::Ok){++report.assigned;break;}
            *next=choices.back();choices.pop_back();
        }
    }
    return report;
}
}
