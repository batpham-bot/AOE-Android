#pragma once
#include <array>
#include <cstddef>

namespace aoe::prototype_ui {
// Logical-pixel layout shared by drawing and touch dispatch.
struct Rect {
    int x,y,w,h;
    constexpr bool contains(int px,int py) const {
        return px>=x && px<x+w && py>=y && py<y+h;
    }
};
inline constexpr Rect viewport{22,46,916,400};
inline constexpr Rect minimap{756,334,182,112};
inline constexpr Rect mapButton{796,5,142,36};
inline constexpr Rect commandPanel{0,450,960,90};
enum class Page : unsigned { Orders, Economy, Build, Train, Research };
inline constexpr std::array<const char*,5> pageNames{"ORDERS","ECONOMY","BUILD","TRAIN","RESEARCH"};
struct Command { const char* label; int legacyX,legacyY; };
inline constexpr Command orders[]{{"SELECT ARMY",80,515},{"BOX SELECT",690,515}};
inline constexpr Command economy[]{{"VILLAGER",225,515},{"HOUSE",308,515},{"FARM",449,515},{"STORAGE",75,53},{"GRANARY",185,53}};
inline constexpr Command build[]{{"BARRACKS",390,515},{"RANGE",305,53},{"STABLE",540,53},{"WORKSHOP",782,53},{"TOWER",660,73},{"WALL",780,73}};
inline constexpr Command train[]{{"SOLDIER",845,515},{"ARCHER",410,53},{"CAVALRY",650,53},{"CATAPULT",890,53}};
inline constexpr Command research[]{{"NEXT AGE",545,515},{"ATTACK",81,73},{"ARMOR",201,73},{"GATHER",321,73}};
struct Commands {const Command* data; unsigned count;};
template<std::size_t N> constexpr Commands list(const Command (&a)[N]) {
    return {a,static_cast<unsigned>(N)};
}
constexpr Commands commands(Page page) {
    switch(page){
        case Page::Orders:return list(orders);
        case Page::Economy:return list(economy);
        case Page::Build:return list(build);
        case Page::Train:return list(train);
        case Page::Research:return list(research);
    }
    return {nullptr,0};
}
constexpr Rect slot(unsigned i,unsigned n,int y,int height) {
    if(n==0 || i>=n)return {};
    const int left=22+916*int(i)/int(n);
    const int right=22+916*int(i+1)/int(n);
    return {left,y,right-left-6,height};
}
constexpr Rect tabRect(unsigned i){return slot(i,5,456,28);}
constexpr Rect actionRect(unsigned i,unsigned n){return slot(i,n,490,44);}
constexpr int tabHit(int x,int y){
    for(unsigned i=0;i<pageNames.size();++i)if(tabRect(i).contains(x,y))return int(i);
    return -1;
}
constexpr const Command* actionHit(Page page,int x,int y){
    const auto c=commands(page);
    for(unsigned i=0;i<c.count;++i)if(actionRect(i,c.count).contains(x,y))return c.data+i;
    return nullptr;
}
} // namespace aoe::prototype_ui
