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
                                     Formation mode,bool engage=false,bool repeating=false){
    FormationReport report;
    std::vector<Id> remaining;
    double cx=0,cy=0;
    for(auto id:ids)if(const auto* u=m.unit(id);u&&u->owner==owner&&
        (!(engage||repeating)||u->kind!=UnitKind::Crew)&&
        std::find(remaining.begin(),remaining.end(),id)==remaining.end()){
        remaining.push_back(id);cx+=u->x;cy+=u->y;
    }
    report.eligible=static_cast<unsigned>(remaining.size());
    if(remaining.empty())return report;
    report.result=Result::Blocked;
    if(!m.inside(to)||mode==Formation::Compact)return report;
    const double dx=to.x-cx/report.eligible,dy=to.y-cy/report.eligible;
    const bool xAxis=std::abs(dx)>=std::abs(dy);
    const int fx=xAxis?(dx<0?-1:1):0,fy=xAxis?0:(dy<0?-1:1);
    const auto slots=formationSlots(mode,to,fx,fy,report.eligible);

    // Match each intended slot to its nearest unused unit. IDs break ties,
    // so identical selections in a different order produce the same orders.
    struct Planned {Id id;Cell slot;bool assigned=false;};
    std::vector<Planned> plan;
    for(auto p:slots){
        const auto closest=std::min_element(remaining.begin(),remaining.end(),[&](Id a,Id b){
            const auto* u=m.unit(a);const auto* v=m.unit(b);
            const float da=distance(u->x,u->y,float(p.x),float(p.y)),db=distance(v->x,v->y,float(p.x),float(p.y));
            return da==db?a<b:da<db;
        });
        plan.push_back({*closest,p,false});remaining.erase(closest);
    }

    std::vector<Cell> used;
    auto assign=[&](Planned& job,Cell p){
        auto* u=m.unit(job.id);
        if(!u||!m.goalFree(*u,p)||std::any_of(used.begin(),used.end(),[&](Cell q){return same(p,q);}))return false;
        const auto result=repeating?m.patrol(job.id,p):m.move(job.id,p,engage);
        if(result!=Result::Ok)return false;
        job.assigned=true;used.push_back(p);++report.assigned;return true;
    };
    // Reserve every feasible ideal slot before trying alternatives. A blocked
    // rank must not take another rank's unobstructed slot.
    for(auto& job:plan)assign(job,job.slot);
    for(auto& job:plan)if(!job.assigned){
        const Cell center{std::clamp(job.slot.x,0,m.board().columns-1),std::clamp(job.slot.y,0,m.board().rows-1)};
        for(int radius=0;radius<=6&&!job.assigned;++radius)
            for(int dy=-radius;dy<=radius&&!job.assigned;++dy)
                for(int dx=-radius;dx<=radius&&!job.assigned;++dx){
                    if(std::max(std::abs(dx),std::abs(dy))!=radius)continue;
                    assign(job,{center.x+dx,center.y+dy});
                }
    }
    if(report.assigned)report.result=Result::Ok;
    return report;
}
}
