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
// One bounded breadth-first search finds the closest of several valid goal
// cells, preserving input goal order for equal path lengths. The neighbor
// order is stable, so results are deterministic across runs/platforms.
inline std::vector<Cell> findPathToAny(int width,int height,
    const std::vector<std::uint8_t>& blocked,Cell start,const std::vector<Cell>& goals){
    if(width<=0||height<=0||width>512||height>512||goals.empty())return {};
    const int count=width*height;
    if(blocked.size()!=std::size_t(count))return {};
    if(goals.size()==1)return findPath(width,height,blocked,start,goals.front());
    auto inside=[&](Cell c){return c.x>=0&&c.y>=0&&c.x<width&&c.y<height;};
    if(!inside(start))return {};
    const int from=start.y*width+start.x;if(blocked[from])return {};
    std::vector<int> ranks(count,-1);int rank=0;
    for(auto g:goals)if(inside(g)&&!blocked[g.y*width+g.x]){
        const int idx=g.y*width+g.x;if(ranks[idx]<0)ranks[idx]=rank++;
    }
    if(!rank)return {};
    if(rank==1){
        const auto g=std::find(ranks.begin(),ranks.end(),0)-ranks.begin();
        return findPath(width,height,blocked,start,{int(g%width),int(g/width)});
    }
    std::vector<int> parent(count,-1),distance(count,-1),queue;
    queue.reserve(count);queue.push_back(from);parent[from]=from;distance[from]=0;
    int goal=-1;
    constexpr int dx[]={1,0,-1,0},dy[]={0,1,0,-1};
    for(std::size_t head=0;head<queue.size();++head){
        const int p=queue[head],d=distance[p];
        if(goal>=0&&d>distance[goal])break;
        if(ranks[p]>=0&&(goal<0||ranks[p]<ranks[goal]))goal=p;
        if(goal>=0)continue;
        for(int i=0;i<4;++i){
            const Cell n{p%width+dx[i],p/width+dy[i]};if(!inside(n))continue;
            const int q=n.y*width+n.x;if(blocked[q]||parent[q]>=0)continue;
            parent[q]=p;distance[q]=d+1;queue.push_back(q);
        }
    }
    if(goal<0)return {};
    std::vector<Cell> route;
    for(int p=goal;;p=parent[p]){route.push_back({p%width,p/width});if(p==from)break;}
    std::reverse(route.begin(),route.end());return route;
}

}
