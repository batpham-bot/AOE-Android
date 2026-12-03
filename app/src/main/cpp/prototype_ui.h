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
inline constexpr Rect viewport{22,99,916,347};
inline constexpr Rect minimap{756,334,182,112};
inline constexpr Rect mapButton{796,5,142,36};
inline constexpr Rect resumeButton{746,107,184,36};
inline constexpr Rect commandPanel{0,450,960,90};
// Placement preview occupies a small, non-overlapping corner of the world.
inline constexpr Rect placementPanel{28,105,408,72};
inline constexpr Rect placementConfirm{36,139,190,30},placementCancel{236,139,192,30};
inline constexpr Rect restartOffer{302,278,174,42},nextMission{486,278,174,42};
inline constexpr Rect missionPanel{184,82,592,336},missionCancel{604,380,152,30};
inline constexpr Rect missionRow(unsigned i){return {204,165+int(i)*62,552,55};}
inline constexpr Rect difficultyRect(unsigned i){return {204+188*int(i),125,176,33};}
constexpr int difficultyHit(int x,int y){for(unsigned i=0;i<3;++i)if(difficultyRect(i).contains(x,y))return int(i);return -1;}
constexpr int missionHit(int x,int y){for(unsigned i=0;i<3;++i)if(missionRow(i).contains(x,y))return int(i);return -1;}
inline constexpr Rect restartYes{326,270,138,44},restartNo{496,270,138,44};
inline constexpr Rect producerPanel{108,100,744,330},producerPrev{128,386,150,32},
    producerNext{288,386,150,32},producerClose{682,386,150,32};
inline constexpr unsigned producersPerPage=4;
inline constexpr Rect producerRow(unsigned i){return {128,151+54*int(i),704,49};}
inline constexpr Rect queueSlot(unsigned row,unsigned slot){return {370+150*int(slot),producerRow(row).y+8,143,32};}
constexpr int producerHit(int x,int y){for(unsigned i=0;i<producersPerPage;++i)if(producerRow(i).contains(x,y))return int(i);return -1;}
// A non-destructive in-match help overlay; navigation uses the same
// rectangles for drawing and touch dispatch.
inline constexpr Rect guidePanel{130,100,700,314},guidePrev{154,365,146,36},
    guideNext{310,365,146,36},guideClose{664,365,142,36};
struct GuidePage {const char* title;std::array<const char*,6> lines;};
inline constexpr std::array<GuidePage,5> guidePages{{
    {"TOUCH AND CAMERA",{{"TAP A FRIENDLY UNIT OR BUILDING TO SELECT IT.",
        "TAP LAND TO MOVE. DRAG TO PAN. PINCH TO ZOOM.",
        "TAP OR DRAG THE MINIMAP TO MOVE THE CAMERA.",
        "ORDERS > BOX SELECT THEN DRAG A BOX AROUND YOUR UNITS.",
        "SQUADS > SET STORES A GROUP. SELECT RECALLS IT.",
        "MATCH > PAUSE FREEZES TIME. TAP RESUME MATCH TO PLAY."}}},
    {"ECONOMY",{{"SELECT CREW THEN TAP A RESOURCE TO GATHER IT.",
        "CREW DELIVER CARGO TO THE CORE OR A DEPOT.",
        "ECONOMY > IDLE CREW FINDS A FREE WORKER.",
        "HABITATS ADD POPULATION SPACE. GARDENS PRODUCE SUPPLY.",
        "SELECT CREW, CHOOSE BUILDING, TAP LAND AND CONFIRM.",
        "TAP A DAMAGED FRIENDLY BUILDING WITH CREW TO REPAIR."}}},
    {"COMBAT",{{"SELECT COMBAT UNITS THEN TAP AN ENEMY TO ATTACK.",
        "ATTACK MOVE ENGAGES ENEMIES ALONG A ONE-WAY ROUTE.",
        "PATROL REPEATS BETWEEN THE START AND THE TAPPED TILE.",
        "PATROL UNITS ENGAGE TARGETS IN RANGE THEN CONTINUE.",
        "STOP CANCELS MOVEMENT OR PATROL. IDLE GUARDS DEFEND.",
        "USE SQUADS FOR QUICK CONTROL OF SEPARATE GROUPS."}}},
    {"TRAINING AND RESEARCH",{{"BUILD A YARD TO TRAIN GUARDS AND RANGERS.",
        "NEXT TIER UNLOCKS THE MACHINE SHOP AND TOWERS.",
        "TRAINING RESERVES RESOURCES AND POPULATION.",
        "TRAIN > PRODUCERS LISTS ALL YOUR PRODUCTION SITES.",
        "TRAIN > RALLY SETS THE DESTINATION FOR NEW UNITS.",
        "BUTTONS SHOW COSTS, QUEUE SPACE AND RESEARCH LOCKS."}}},
    {"MISSIONS AND SAVES",{{"MATCH > MISSIONS LETS YOU CHOOSE MISSION AND DIFFICULTY.",
        "RELAXED GIVES YOU MORE TIME BEFORE ENEMY RAIDS.",
        "STANDARD IS THE NORMAL CHALLENGE. VETERAN STARTS EARLY.",
        "MATCH > SAVE STORES A MANUAL SLOT. LOAD RESTORES IT.",
        "A COLD START RESTORES AUTOSAVE PAUSED. TAP RESUME.",
        "DATA / IMPORT OPENS THE READ-ONLY DATA LIBRARY."}}}
}};
constexpr unsigned guideNavigate(unsigned page,int x,int y){
    if(guidePrev.contains(x,y)&&page>0)return page-1;
    if(guideNext.contains(x,y)&&page+1<guidePages.size())return page+1;
    return page;
}
enum class Page : unsigned { Orders, Economy, Build, Train, Research, Match, Squads };
enum class Action : unsigned {
    AllGuards,AllCrew,Box,Stop,Return,Pause,Restart,
    Crew,Habitat,Garden,Depot,Yard,MachineShop,Tower,Barrier,
    Guard,Ranger,Rover,Ram,Tier,Power,Armor,Logistics,AttackMove,Save,Load,Sound,Rally,CancelQueue,Missions,IdleCrew,Set1,Recall1,Set2,Recall2,Set3,Recall3,Patrol,Guide,Producers
};
inline constexpr std::array<const char*,7> pageNames{"ORDERS","ECONOMY","BUILD","TRAIN","RESEARCH","MATCH","SQUADS"};
struct Command { const char* label; Action action; };
inline constexpr Command orders[]{{"ALL GUARDS",Action::AllGuards},{"ALL CREW",Action::AllCrew},{"BOX SELECT",Action::Box},
    {"STOP",Action::Stop},{"RETURN",Action::Return},{"ATTACK MOVE",Action::AttackMove},{"PATROL",Action::Patrol}};
inline constexpr Command match[]{{"PAUSE",Action::Pause},{"RESTART",Action::Restart},{"SAVE",Action::Save},{"LOAD",Action::Load},{"SOUND",Action::Sound},{"MISSIONS",Action::Missions},{"GUIDE",Action::Guide}};
inline constexpr Command economy[]{{"CREW",Action::Crew},{"HABITAT",Action::Habitat},{"GARDEN",Action::Garden},{"DEPOT",Action::Depot},{"IDLE CREW",Action::IdleCrew}};
inline constexpr Command build[]{{"YARD",Action::Yard},{"MACHINE SHOP",Action::MachineShop},{"TOWER",Action::Tower},{"BARRIER",Action::Barrier}};
inline constexpr Command train[]{{"CREW",Action::Crew},{"GUARD",Action::Guard},{"RANGER",Action::Ranger},{"ROVER",Action::Rover},{"RAM",Action::Ram},{"RALLY",Action::Rally},{"CANCEL LAST",Action::CancelQueue},{"PRODUCERS",Action::Producers}};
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
