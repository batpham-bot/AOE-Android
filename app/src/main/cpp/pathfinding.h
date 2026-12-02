#pragma once
#include <vector>
#include <queue>
#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <tuple>
#include <functional>

namespace aoe {
struct Cell { int x, y; };
inline std::vector<Cell> findPath(int width, int height,
    const std::vector<std::uint8_t>& blocked, Cell start, Cell goal) {
    if(width<=0 || height<=0 || width>512 || height>512) return {};
    const int count=width*height;
    if(blocked.size()!=static_cast<std::size_t>(count)) return {};
    auto inside=[&](Cell c){return c.x>=0 && c.y>=0 && c.x<width && c.y<height;};
    if(!inside(start)||!inside(goal)) return {};
    const int from=start.y*width+start.x, to=goal.y*width+goal.x;
    if(blocked[from]||blocked[to]) return {};
    std::vector<int> parent(count,-1);
    std::vector<int> distance(count, count+1);
    using Entry=std::tuple<int,int,int>;
    std::priority_queue<Entry,std::vector<Entry>,std::greater<Entry>> pending;
    auto heuristic=[&](int p){return std::abs(p%width-goal.x)+std::abs(p/width-goal.y);};
    parent[from]=from;
    distance[from]=0;
    pending.emplace(heuristic(from),0,from);
    constexpr int dx[]={1,0,-1,0}, dy[]={0,1,0,-1};
    while(!pending.empty()) {
        auto [score,g,p]=pending.top(); pending.pop();
        if(g!=distance[p])continue;
        if(p==to)break;
        for(int i=0;i<4;++i) {
            Cell n{p%width+dx[i],p/width+dy[i]};
            if(!inside(n)) continue;
            int q=n.y*width+n.x;
            if(blocked[q]||g+1>=distance[q]) continue;
            distance[q]=g+1; parent[q]=p;
            pending.emplace(g+1+heuristic(q),g+1,q);
        }
    }
    if(parent[to]<0) return {};
    std::vector<Cell> route;
    for(int p=to;;p=parent[p]) {
        route.push_back({p%width,p/width});
        if(p==from) break;
    }
    std::reverse(route.begin(),route.end());
    return route;
}
}
