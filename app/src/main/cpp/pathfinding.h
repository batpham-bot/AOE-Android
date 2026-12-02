#pragma once
#include <vector>
#include <queue>
#include <algorithm>
#include <cstdint>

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
    std::queue<int> pending;
    parent[from]=from;
    pending.push(from);
    constexpr int dx[]={1,0,-1,0}, dy[]={0,1,0,-1};
    while(!pending.empty() && parent[to]<0) {
        int p=pending.front(); pending.pop();
        for(int i=0;i<4;++i) {
            Cell n{p%width+dx[i],p/width+dy[i]};
            if(!inside(n)) continue;
            int q=n.y*width+n.x;
            if(blocked[q]||parent[q]>=0) continue;
            parent[q]=p; pending.push(q);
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
