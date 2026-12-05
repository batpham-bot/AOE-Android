#pragma once
#include <vector>
#include <queue>
#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <tuple>
#include <functional>
#include <limits>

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
// A* to the closest reachable goal. Distance to the goal rectangle is a
// lower bound, and the search keeps equal-cost candidates for stable goal ties.
inline std::vector<Cell> findPathToAny(int width, int height,
    const std::vector<std::uint8_t>& blocked, Cell start, const std::vector<Cell>& goals) {
    if (width <= 0 || height <= 0 || width > 512 || height > 512 || goals.empty()) return {};
    const int count = width * height;
    const auto inside = [&](Cell c) {
        return c.x >= 0 && c.y >= 0 && c.x < width && c.y < height;
    };
    if (blocked.size() != std::size_t(count) || !inside(start)) return {};
    if (goals.size() == 1) return findPath(width, height, blocked, start, goals.front());
    const int from = start.y * width + start.x;
    if (blocked[from]) return {};

    std::vector<int> ranks(count, -1);
    Cell low{width, height}, high{-1, -1};
    int rank = 0;
    for (auto goal : goals) {
        if (!inside(goal)) continue;
        const int index = goal.y * width + goal.x;
        if (blocked[index] || ranks[index] >= 0) continue;
        ranks[index] = rank++;
        low = {std::min(low.x, goal.x), std::min(low.y, goal.y)};
        high = {std::max(high.x, goal.x), std::max(high.y, goal.y)};
    }
    if (!rank) return {};
    if (rank == 1) return findPath(width, height, blocked, start, low);

    const auto heuristic = [&](Cell c) {
        return std::max({0, low.x - c.x, c.x - high.x}) +
            std::max({0, low.y - c.y, c.y - high.y});
    };
    std::vector<int> parent(count, -1), distance(count, std::numeric_limits<int>::max());
    using Entry = std::tuple<int, int, int>;
    std::priority_queue<Entry, std::vector<Entry>, std::greater<Entry>> pending;
    parent[from] = from;
    distance[from] = 0;
    pending.emplace(heuristic(start), 0, from);
    int best = -1;
    constexpr Cell directions[] = {{1,0}, {0,1}, {-1,0}, {0,-1}};
    while (!pending.empty()) {
        auto [estimate, cost, index] = pending.top();
        pending.pop();
        if (best >= 0 && estimate > distance[best]) break;
        if (cost != distance[index]) continue;
        if (ranks[index] >= 0) {
            if (best < 0 || cost < distance[best] ||
                (cost == distance[best] && ranks[index] < ranks[best])) best = index;
            continue;
        }
        if (best >= 0 && cost >= distance[best]) continue;
        for (auto direction : directions) {
            const Cell next{index % width + direction.x, index / width + direction.y};
            if (!inside(next)) continue;
            const int neighbor = next.y * width + next.x;
            if (blocked[neighbor] || cost + 1 >= distance[neighbor]) continue;
            parent[neighbor] = index;
            distance[neighbor] = cost + 1;
            pending.emplace(cost + 1 + heuristic(next), cost + 1, neighbor);
        }
    }
    if (best < 0) return {};
    std::vector<Cell> route;
    for (int index = best;; index = parent[index]) {
        route.push_back({index % width, index / width});
        if (index == from) break;
    }
    std::reverse(route.begin(), route.end());
    return route;
}

}
