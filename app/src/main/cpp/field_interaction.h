#pragma once
#include "prototype_ui.h"
#include "rts_match.h"

namespace aoe::field_ui {
// The fixed logical projection is used by drawing, touch picking, panning,
// anchored zoom and the minimap. Camera offsets retain the existing save format.
struct Point {float x,y;};
struct Camera {int x=0,y=0;float zoom=1.f;rts::BoardSize board{};};
inline constexpr Point origin{480,285};
inline float fitZoom(float z){return std::clamp(z,.75f,1.75f);}
inline Camera clamp(Camera c){
    c.x=std::clamp(c.x,std::min(-440,-(c.board.columns-9)*20),std::max(300,(c.board.rows+7)*20));
    c.y=std::clamp(c.y,std::min(-320,200-(c.board.columns+c.board.rows-2)*10),200);
    c.zoom=fitZoom(c.zoom);return c;
}
inline Point world(Camera c,float x,float y){return {480+c.x+(x-y-8)*20,85+c.y+(x+y)*10};}
inline Point unscale(Camera c,Point p){return {origin.x+(p.x-origin.x)/c.zoom,origin.y+(p.y-origin.y)/c.zoom};}
inline Point project(Camera c,float x,float y){
    auto p=world(c,x,y);
    return {origin.x+(p.x-origin.x)*c.zoom,origin.y+(p.y-origin.y)*c.zoom};
}
inline Point unproject(Camera c,Point p){
    auto q=unscale(c,p);
    const float a=(q.x-480-c.x)/20+8,b=(q.y-85-c.y)/10;
    return {(a+b)/2,(b-a)/2};
}
inline Cell cellAt(Camera c,Point p){
    auto q=unproject(c,p);return {int(std::lround(q.x)),int(std::lround(q.y))};
}
inline Camera center(Camera c,Point tile){
    c.x=int(std::lround(-(tile.x-tile.y-8)*20));
    c.y=int(std::lround(200-(tile.x+tile.y)*10));
    return clamp(c);
}
inline Camera pan(Camera initial,Point from,Point to){
    initial.x+=int(std::lround((to.x-from.x)/initial.zoom));
    initial.y+=int(std::lround((to.y-from.y)/initial.zoom));
    return clamp(initial);
}
// Keep the map coordinate originally between the fingers under the new
// midpoint; derive from the gesture start to avoid per-event rounding drift.
inline Camera pinch(Camera initial,Point from,Point to,float factor){
    const float next=fitZoom(initial.zoom*factor);
    initial.x+=int(std::lround((to.x-origin.x)/next-(from.x-origin.x)/initial.zoom));
    initial.y+=int(std::lround((to.y-origin.y)/next-(from.y-origin.y)/initial.zoom));
    initial.zoom=next;
    return clamp(initial);
}
inline constexpr prototype_ui::Rect miniContent{prototype_ui::minimap.x+6,prototype_ui::minimap.y+6,170,100};
inline prototype_ui::Rect minimapRect(rts::BoardSize board={}){
    const int w=std::min(miniContent.w,miniContent.h*board.columns/board.rows);
    const int h=std::min(miniContent.h,miniContent.w*board.rows/board.columns);
    return {miniContent.x+(miniContent.w-w)/2,miniContent.y+(miniContent.h-h)/2,w,h};
}
inline Point minimapPoint(Point tile,rts::BoardSize board={}){
    const auto r=minimapRect(board);
    return {r.x+(tile.x+.5f)*r.w/board.columns,r.y+(tile.y+.5f)*r.h/board.rows};
}
inline Cell minimapCell(Point p,rts::BoardSize board={}){
    const auto r=minimapRect(board);
    return {std::clamp(int(std::floor((p.x-r.x)*board.columns/r.w)),0,board.columns-1),
            std::clamp(int(std::floor((p.y-r.y)*board.rows/r.h)),0,board.rows-1)};
}
inline bool sameTarget(prototype_ui::Rect r,int x0,int y0,int x,int y){
    return r.contains(x0,y0)&&r.contains(x,y);
}
inline bool worldHit(int x,int y,bool placing,bool paused=false){
    return prototype_ui::viewport.contains(x,y)&&!prototype_ui::minimap.contains(x,y)&&
           !(placing&&prototype_ui::placementPanel.contains(x,y))&&
           !(paused&&prototype_ui::resumeButton.contains(x,y));
}
inline bool dragged(int x0,int y0,int x,int y){return std::hypot(float(x-x0),float(y-y0))>12.f;}
inline std::vector<rts::Id> boxUnits(const rts::Match& match,Camera c,Point a,Point b,bool paused=false){
    const auto in=[&](Point p){
        return worldHit(int(p.x),int(p.y),false,paused)&&p.x>=std::min(a.x,b.x)&&p.x<=std::max(a.x,b.x)&&
               p.y>=std::min(a.y,b.y)&&p.y<=std::max(a.y,b.y);
    };
    std::vector<rts::Id> ids;
    for(const auto& u:match.units)if(u.owner==0&&u.hp>0){
        auto p=project(c,u.x,u.y);
        if(in(p)||in({p.x,p.y-16*c.zoom}))ids.push_back(u.id);
    }
    return ids;
}
inline const char* placementMessage(const rts::Match& match,const std::vector<rts::Id>& ids,
                                    rts::BuildingKind kind,Cell site,bool visible){
    // No inspection of hidden cells. A free site is only a preliminary
    // check; construct() still checks a current route before charging.
    if(!visible)return "Khám phá vị trí trước";
    for(auto id:ids)if(const auto* u=match.unit(id);u&&u->owner==0&&u->kind==rts::UnitKind::Crew){
        const auto result=match.constructionCheck(id,kind,site);
        return result==rts::Result::Ok?"Đất trống, xác nhận để kiểm tra đường đi":rts::resultText(result);
    }
    return "Chọn công nhân";
}
inline bool placementReady(const rts::Match& match,const std::vector<rts::Id>& ids,
                           rts::BuildingKind kind,Cell site,bool visible){
    if(!visible)return false;
    for(auto id:ids)if(const auto* u=match.unit(id);u&&u->owner==0&&u->kind==rts::UnitKind::Crew)
        return match.constructionCheck(id,kind,site)==rts::Result::Ok;
    return false;
}
}
