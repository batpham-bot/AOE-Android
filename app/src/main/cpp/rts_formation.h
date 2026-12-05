#pragma once
#include "rts_match.h"

namespace aoe::rts {
// Destination layouts only: units retain their own collision-aware routes
// and speeds. The engine does not promise a synchronized march in formation.
enum class Formation { Compact, Line, Column };
inline constexpr Formation nextFormation(Formation f){
    return f==Formation::Compact?Formation::Line:f==Formation::Line?Formation::Column:Formation::Compact;
}
inline constexpr const char* formationName(Formation f){
    return f==Formation::Line?"Hàng ngang":f==Formation::Column?"Hàng dọc":"Tập trung";
}
inline constexpr const char* formationButtonLabel(Formation f){
    return f==Formation::Line?"ĐH: Hàng ngang":f==Formation::Column?"ĐH: Hàng dọc":"ĐH: Tập trung";
}
struct FormationReport {
    Result result=Result::NoSelection;
    unsigned eligible=0,assigned=0;
};

// Use the cardinal direction of travel to orient the ranks. Line is up
// to five abreast; column is up to five deep before adding another file.
// Each rank is centered, including a partially filled final rank.
inline std::vector<Cell> formationSlots(Formation mode,Cell to,int fx,int fy,unsigned n){
    std::vector<Cell> slots;
    for(unsigned i=0;i<n;++i){
        int side=0,back=0;
        if(mode==Formation::Line){
            const unsigned rank=i/5,first=rank*5,count=std::min(5u,n-first);
            side=int(i-first)-int(count-1)/2;back=int(rank);
        }else{
            const unsigned file=i/5,files=(n+4)/5;
            side=int(file)-int(files-1)/2;back=int(i%5);
        }
        slots.push_back({to.x-fx*back-fy*side,to.y-fy*back+fx*side});
    }
    return slots;
}

inline FormationReport moveFormation(Match& m,int owner,const std::vector<Id>& ids,Cell to,
                                     Formation mode,bool engage=false,bool repeating=false,bool append=false){
    FormationReport report;
    std::vector<Id> remaining;
    double cx=0,cy=0;
    for(auto id:ids)if(const auto* u=m.unit(id);u&&u->owner==owner&&
        (!(engage||repeating)||u->kind!=UnitKind::Crew)&&
        std::find(remaining.begin(),remaining.end(),id)==remaining.end()){
        remaining.push_back(id);
        if(append&&Match::travelOrder(u->order)){
            const auto from=m.movementOrigin(*u,true);
            cx+=from.x;cy+=from.y;
        }else{cx+=u->x;cy+=u->y;}
    }
    report.eligible=static_cast<unsigned>(remaining.size());
    if(remaining.empty())return report;
    report.result=Result::Blocked;
    if(!m.inside(to)||mode==Formation::Compact)return report;
    const double dx=to.x-cx/report.eligible,dy=to.y-cy/report.eligible;
    const bool xAxis=std::abs(dx)>=std::abs(dy);
    const int fx=xAxis?(dx<0?-1:1):0,fy=xAxis?0:(dy<0?-1:1);
    const auto slots=formationSlots(mode,to,fx,fy,report.eligible);
    const auto order=repeating?Order::Patrol:engage?Order::AttackMove:Order::Move;

    // Match each intended slot to its nearest unused unit. IDs break ties,
    // so identical selections in a different order produce the same orders.
    struct Planned {Id id;Cell slot;bool assigned=false;};
    std::vector<Planned> plan;
    for(auto p:slots){
        const auto closest=std::min_element(remaining.begin(),remaining.end(),[&](Id a,Id b){
            const auto da=m.movementDistance(*m.unit(a),p,append);
            const auto db=m.movementDistance(*m.unit(b),p,append);
            return da==db?a<b:da<db;
        });
        plan.push_back({*closest,p,false});remaining.erase(closest);
    }

    std::vector<Cell> used;
    // Reserve feasible ideal slots before looking for nearby alternatives.
    for(auto& job:plan){
        auto& u=*m.unit(job.id);
        if(!m.movementSlot(u,job.slot,order,used))continue;
        if(m.moveAmong(u,{job.slot},order,append)!=Result::Ok)continue;
        job.assigned=true;
        used.push_back(job.slot);
        ++report.assigned;
    }
    for(auto& job:plan)if(!job.assigned){
        const Cell center{std::clamp(job.slot.x,0,m.board().columns-1),std::clamp(job.slot.y,0,m.board().rows-1)};
        const auto result=m.moveNear(*m.unit(job.id),center,order,append,used);
        if(result==Result::Ok)++report.assigned;
        else if(append&&(result==Result::QueueFull||
                (result==Result::Invalid&&report.result==Result::Blocked)))report.result=result;
    }
    if(report.assigned)report.result=Result::Ok;
    return report;
}
}
