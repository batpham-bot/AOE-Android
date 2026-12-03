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
inline constexpr Rect restartOffer{302,278,174,42},nextMission{486,278,174,42};
inline constexpr Rect missionPanel{184,82,592,336},missionCancel{604,380,152,30};
inline constexpr Rect missionRow(unsigned i){return {204,165+int(i)*62,552,55};}
inline constexpr Rect difficultyRect(unsigned i){return {204+188*int(i),125,176,33};}
constexpr int difficultyHit(int x,int y){for(unsigned i=0;i<3;++i)if(difficultyRect(i).contains(x,y))return int(i);return -1;}
constexpr int missionHit(int x,int y){for(unsigned i=0;i<3;++i)if(missionRow(i).contains(x,y))return int(i);return -1;}
inline constexpr Rect restartYes{326,270,138,44},restartNo{496,270,138,44};
enum class Page : unsigned { Orders, Economy, Build, Train, Research, Match, Squads };
enum class Action : unsigned {
    AllGuards,AllCrew,Box,Stop,Return,Pause,Restart,
    Crew,Habitat,Garden,Depot,Yard,MachineShop,Tower,Barrier,
    Guard,Ranger,Rover,Ram,Tier,Power,Armor,Logistics,AttackMove,Save,Load,Sound,Rally,CancelQueue,Missions,IdleCrew,Set1,Recall1,Set2,Recall2,Set3,Recall3
};
inline constexpr std::array<const char*,7> pageNames{"ORDERS","ECONOMY","BUILD","TRAIN","RESEARCH","MATCH","SQUADS"};
struct Command { const char* label; Action action; };
inline constexpr Command orders[]{{"ALL GUARDS",Action::AllGuards},{"ALL CREW",Action::AllCrew},{"BOX SELECT",Action::Box},
    {"STOP",Action::Stop},{"RETURN",Action::Return},{"ATTACK MOVE",Action::AttackMove}};
inline constexpr Command match[]{{"PAUSE",Action::Pause},{"RESTART",Action::Restart},{"SAVE",Action::Save},{"LOAD",Action::Load},{"SOUND",Action::Sound},{"MISSIONS",Action::Missions}};
inline constexpr Command economy[]{{"CREW",Action::Crew},{"HABITAT",Action::Habitat},{"GARDEN",Action::Garden},{"DEPOT",Action::Depot},{"IDLE CREW",Action::IdleCrew}};
inline constexpr Command build[]{{"YARD",Action::Yard},{"MACHINE SHOP",Action::MachineShop},{"TOWER",Action::Tower},{"BARRIER",Action::Barrier}};
inline constexpr Command train[]{{"GUARD",Action::Guard},{"RANGER",Action::Ranger},{"ROVER",Action::Rover},{"RAM",Action::Ram},{"RALLY",Action::Rally},{"CANCEL LAST",Action::CancelQueue}};
inline constexpr Command research[]{{"NEXT TIER",Action::Tier},{"POWER",Action::Power},{"ARMOR",Action::Armor},{"LOGISTICS",Action::Logistics}};
inline constexpr Command squads[]{{"SET 1",Action::Set1},{"SELECT 1",Action::Recall1},
    {"SET 2",Action::Set2},{"SELECT 2",Action::Recall2},{"SET 3",Action::Set3},{"SELECT 3",Action::Recall3}};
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
        case Page::Match:return list(match);
        case Page::Squads:return list(squads);
    }
    return {nullptr,0};
}
constexpr Rect slot(unsigned i,unsigned n,int y,int height) {
    if(n==0 || i>=n)return {};
    const int left=22+916*int(i)/int(n);
    const int right=22+916*int(i+1)/int(n);
    return {left,y,right-left-6,height};
}
constexpr Rect tabRect(unsigned i){return slot(i,pageNames.size(),456,28);}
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
