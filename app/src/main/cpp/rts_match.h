#pragma once
#include "rts_skirmish.h"
#include "rts_stats.h"
#include <array>
#include <vector>
#include <deque>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>
#include <optional>
#include <cstddef>

namespace aoe::rts {
// Original RTS rules and maps.
inline constexpr int width=30,height=18,hz=20,crewSight=5;
inline constexpr float step=1.f/hz;
using Id=std::uint32_t;
using Stock=std::array<int,4>; // timber, metal, stone, provisions
enum class UnitKind { Crew, Guard, Ranger, Rover, Ram };
enum class BuildingKind { Core, Habitat, Depot, Garden, Yard, MachineShop, Tower, Barrier, Exchange, Clinic };
enum class Mission { Outpost, SupplyCrossing, HoldRelay, TwinCrossings, SignalNetwork, Skirmish };
struct BoardSize {int columns=width,rows=height;constexpr int cells()const{return columns*rows;}};
inline constexpr BoardSize boardSize(Mission mission){
    if(mission==Mission::Skirmish)return {skirmishColumns,skirmishRows};
    if(mission==Mission::TwinCrossings)return {52,34};
    if(mission==Mission::SignalNetwork)return {42,28};
    return {};
}
inline constexpr bool inside(BoardSize board,Cell p){return p.x>=0&&p.y>=0&&p.x<board.columns&&p.y<board.rows;}
inline constexpr Cell homeCell(Mission mission,int owner){
    if(mission==Mission::Skirmish)return owner?mirrorSkirmish({7,15}):Cell{7,15};
    return mission==Mission::SignalNetwork?(owner?Cell{36,13}:Cell{5,13}):mission==Mission::TwinCrossings?(owner?Cell{45,25}:Cell{6,8}):(owner?Cell{25,10}:Cell{4,7});
}
enum class Difficulty { Relaxed, Standard, Veteran };
inline constexpr unsigned difficultyCount=3;
inline constexpr const char* difficultyName(Difficulty d){
    return d==Difficulty::Relaxed?"Dễ":d==Difficulty::Veteran?"Khó":"Thường";
}
inline constexpr unsigned raidSeconds(Mission m,Difficulty d){
    const unsigned normal=m==Mission::SupplyCrossing?75u:m==Mission::HoldRelay?35u:(m==Mission::TwinCrossings||m==Mission::Skirmish)?60u:45u;
    return d==Difficulty::Relaxed?normal+70:d==Difficulty::Veteran?normal*2/3:normal;
}
inline constexpr unsigned crewLimit(Difficulty d){
    return d==Difficulty::Relaxed?4u:d==Difficulty::Veteran?8u:6u;
}
inline constexpr unsigned campaignMissionCount=5,missionCount=campaignMissionCount+1;
inline constexpr int supplyGoal=140,relaySeconds=150;
inline constexpr std::array<Cell,3> signalCells{{{20,5},{20,13},{20,22}}};
inline constexpr unsigned signalHoldTicks=30*hz;
inline constexpr float signalRadius=2.5f;
enum class SignalState { Neutral, Friendly, Hostile, Contested };
inline constexpr const char* missionName(Mission m){
    switch(m){case Mission::SupplyCrossing:return "Đường tiếp tế";case Mission::HoldRelay:return "Giữ căn cứ";case Mission::TwinCrossings:return "Hai lối vượt";case Mission::SignalNetwork:return "Ba đài tín hiệu";case Mission::Skirmish:return "Đấu tùy chọn";default:return "Tiền đồn";}
}
inline constexpr const char* missionGoal(Mission m){
    switch(m){case Mission::SupplyCrossing:return "Xây 2 kho, tích 140 tiếp tế";case Mission::HoldRelay:return "Bảo vệ căn cứ trong 150 giây";case Mission::TwinCrossings:return "Vượt sông, phá căn cứ đối phương";case Mission::SignalNetwork:return "Giữ 2/3 đài trong 30 giây";default:return "Phá căn cứ đối phương";}
}
enum class Order { Idle, Move, Gather, Deliver, Build, Repair, Attack, AttackMove, Patrol, Escort };
enum class Stance { Defensive, Assault, Passive };
inline constexpr const char* stanceName(Stance s){
    return s==Stance::Assault?"Công kích":s==Stance::Passive?"Thụ động":"Tự vệ";
}
inline constexpr const char* orderName(Order o){
    switch(o){
        case Order::Move:return "Di chuyển";
        case Order::Gather:return "Thu thập";
        case Order::Deliver:return "Chuyển hàng";
        case Order::Build:return "Đang xây";
        case Order::Repair:return "Đang sửa";
        case Order::Attack:return "Tấn công";
        case Order::AttackMove:return "Vừa đi vừa đánh";
        case Order::Patrol:return "Tuần tra";
        case Order::Escort:return "Hộ tống";
        default:return "Rảnh";
    }
}
enum class Research { None, Tier, Power, Armor, Logistics };
inline constexpr unsigned researchJobLimit=4;
inline constexpr const char* researchName(Research kind){
    switch(kind){case Research::Tier:return "Nâng cấp";case Research::Power:return "Sức mạnh";
    case Research::Armor:return "Giáp";case Research::Logistics:return "Hậu cần";default:return "Không có";}
}
struct TechLevels {int tier=1,power=0,armor=0,logistics=0;};
inline int researchLevel(const TechLevels& levels,Research kind){
    switch(kind){case Research::Tier:return levels.tier;case Research::Power:return levels.power;
    case Research::Armor:return levels.armor;case Research::Logistics:return levels.logistics;default:return 0;}
}
inline Stock researchPrice(const TechLevels& levels,Research kind){
    if(kind==Research::None)return {};
    if(kind==Research::Tier)return {30*levels.tier,15*levels.tier,10,45*levels.tier};
    const int level=researchLevel(levels,kind);
    return {10+5*level,12+5*level,0,16+8*level};
}
inline bool validResearch(Research kind){return kind>=Research::Tier&&kind<=Research::Logistics;}
inline bool researchAllowed(const TechLevels& levels,Research kind){
    return validResearch(kind)&&(kind==Research::Tier?levels.tier<3:researchLevel(levels,kind)<levels.tier);
}
inline void applyResearch(TechLevels& levels,Research kind){
    switch(kind){case Research::Tier:++levels.tier;break;case Research::Power:++levels.power;break;
    case Research::Armor:++levels.armor;break;case Research::Logistics:++levels.logistics;break;default:break;}
}
enum class ProductionState { Unfinished, Empty, Training, Ready, NoCapacity, ExitBlocked };
enum class Result { Ok, Invalid, Blocked, NoFunds, NoCapacity, NeedsTier, QueueFull, NoProducer, NoSelection, CoolingDown };
inline const char* resultText(Result result){
    switch(result){
        case Result::Ok:return "Đã nhận lệnh";
        case Result::Blocked:return "Đường đi hoặc vị trí bị chặn";
        case Result::NoFunds:return "Không đủ tài nguyên";
        case Result::NoCapacity:return "Xây thêm nhà ở";
        case Result::NeedsTier:return "Cần cấp cao hơn";
        case Result::QueueFull:return "Hàng đợi đầy";
        case Result::NoProducer:return "Chưa có công trình sản xuất hoàn chỉnh";
        case Result::NoSelection:return "Chọn công nhân hoặc đơn vị";
        case Result::CoolingDown:return "Đang chờ hồi phục";
        default:return "Lệnh không hợp lệ";
    }
}
struct UnitSpec {const char* name;Stock cost;int hp,damage,interval,train,tier;float speed,range;BuildingKind producer;};
inline constexpr std::array<UnitSpec,5> unitSpecs{{
    {"Công nhân",{0,0,0,24},36,2,22,100,1,2.4f,1.1f,BuildingKind::Core},
    {"Bộ binh",{0,8,0,18},70,9,18,130,1,2.6f,1.25f,BuildingKind::Yard},
    {"Xạ thủ",{16,0,0,20},46,7,23,150,1,2.3f,4.0f,BuildingKind::Yard},
    {"Xe trinh sát",{0,14,0,30},82,10,18,170,2,4.0f,1.3f,BuildingKind::MachineShop},
    {"Xe công thành",{34,25,0,0},120,21,38,230,3,1.5f,3.0f,BuildingKind::MachineShop}
}};
struct BuildingSpec {const char* name;Stock cost;int hp,work,tier,capacity;};
inline constexpr std::array<BuildingSpec,10> buildingSpecs{{
    {"Căn cứ",{0,0,0,0},480,0,1,5},
    {"Nhà ở",{18,0,5,0},150,110,1,4},
    {"Kho hàng",{24,0,4,0},180,120,1,0},
    {"Vườn",{15,0,0,0},90,80,1,0},
    {"Doanh trại",{32,0,8,0},220,150,1,0},
    {"Xưởng máy",{40,12,10,0},260,200,2,0},
    {"Tháp canh",{12,0,25,0},180,150,2,0},
    {"Hàng rào",{0,0,6,0},130,55,1,0},
    {"Trạm đổi",{28,8,10,0},200,150,2,0},
    {"Trạm y tế",{30,0,12,12},190,140,2,0}
}};
inline const UnitSpec& spec(UnitKind k){return unitSpecs[static_cast<unsigned>(k)];}
inline const BuildingSpec& spec(BuildingKind k){return buildingSpecs[static_cast<unsigned>(k)];}
inline bool same(Cell a,Cell b){return a.x==b.x&&a.y==b.y;}
inline bool inside(Cell p){return inside(BoardSize{},p);}
inline float distance(float x,float y,float a,float b){return std::hypot(x-a,y-b);}
inline bool water(Cell p){
    // Two fixed ponds and a broad central land corridor. Not a random map.
    return (p.x>=13&&p.x<=16&&((p.y>=1&&p.y<=5)||(p.y>=12&&p.y<=16)))||
           (p.x>=27&&p.y<=2)||(p.x<=2&&p.y>=15);
}
inline bool water(Mission mission,Cell p,unsigned mapCode=defaultMapCode){
    if(mission==Mission::Skirmish)return skirmishWater(mapCode,p);
    if(mission==Mission::SignalNetwork){
        return (p.x>=18&&p.x<=22&&((p.y>=8&&p.y<=10)||(p.y>=16&&p.y<=18)))||
            (p.x>=12&&p.x<=15&&p.y>=1&&p.y<=4)||(p.x>=28&&p.x<=31&&p.y>=23&&p.y<=26);
    }
    if(mission==Mission::TwinCrossings){
        // Authored 52×34 board: two broad causeways in a winding river,
        // plus wetlands at the north-west and south-east corners.
        const int bank=23+(p.y>=14&&p.y<25?2:0);
        const bool passage=(p.y>=6&&p.y<=10)||(p.y>=23&&p.y<=27);
        return (p.x>=bank&&p.x<=bank+4&&!passage)||
            (p.x<=3&&p.y>=23)||(p.x>=48&&p.y<=10)||
            (p.x>=12&&p.x<=16&&p.y>=25&&p.y<=29)||
            (p.x>=35&&p.x<=39&&p.y>=3&&p.y<=7);
    }
    if(mission==Mission::SupplyCrossing){
        // A river broken by two broad, fixed land bridges.
        return (p.x>=13&&p.x<=16&&!((p.y>=5&&p.y<=7)||(p.y>=11&&p.y<=13)))||
               (p.x<=2&&p.y<=3)||(p.x>=27&&p.y>=15);
    }
    if(mission==Mission::HoldRelay){
        // A defensible land corridor with wetlands to either side.
        return (p.x>=11&&p.x<=18&&(p.y<=4||p.y>=13))||
               (p.x<=2&&p.y>=12)||(p.x>=28&&p.y<=4);
    }
    return water(p);
}
struct Node {Cell cell;unsigned kind;int remaining;Id garden=0;};
inline constexpr unsigned waypointLimit=8;
struct Waypoint {Cell goal;bool engage;};
struct Unit {
    Id id=0;int owner=0;UnitKind kind=UnitKind::Crew;int hp=0;
    float x=0,y=0;
    Order order=Order::Idle;
    Stance stance=Stance::Defensive;
    Id target=0,visualTarget=0; // transient hit feedback
    int node=-1,resumeNode=-1,cargo=0,cargoKind=-1;
    int cooldown=0,work=0,retry=0,flash=0;
    Cell goal{},patrolOther{}; // Patrol swaps these two endpoints on arrival.
    std::optional<Cell> lastSeenTarget; // Direct attack ordered under shared vision.
    std::vector<Cell> route;
    std::vector<Waypoint> waypoints;
    std::size_t next=0;
};
struct Building {
    Id id=0;int owner=0;BuildingKind kind=BuildingKind::Core;Cell cell{};
    int hp=0,work=0,cooldown=0,trainRemaining=0;
    std::deque<UnitKind> queue;
    bool hasRally=false;Cell rally{};
    int rallyNode=-1;
    Id visualTarget=0;
    bool complete() const {return hp>0&&work>=spec(kind).work;}
};
struct Team {
    Statistics stats;
    Stock stock{{72,20,20,70}};
    int tier=1,power=0,armor=0,logistics=0;
    Research research=Research::None;
    int researchRemaining=0;
    // Waiting jobs have already paid their projected price. Order is
    // significant because changing levels can alter prices/prerequisites.
    std::deque<Research> researchQueue;
    TechLevels levels()const{return {tier,power,armor,logistics};}
    void levels(const TechLevels& l){tier=l.tier;power=l.power;armor=l.armor;logistics=l.logistics;}
};
enum Event : unsigned { Strike=1, Completed=2 };
enum class StrikeKind { Melee, Arrow, Siege, Tower };
inline constexpr StrikeKind strikeKind(UnitKind kind){
    return kind==UnitKind::Ranger?StrikeKind::Arrow:kind==UnitKind::Ram?StrikeKind::Siege:StrikeKind::Melee;
}
// Transient, bounded presentation data. Coordinates are the actual impact
// location at the simulation hit, not a future projectile or a live target.
struct StrikeEffect {
    Id source=0,target=0;
    int owner=0,damage=0;
    StrikeKind kind=StrikeKind::Melee;
    float x=0,y=0,tx=0,ty=0;
    bool lethal=false,structure=false;
    std::uint64_t tick=0;
    unsigned lifetime()const{return lethal?16u:8u;}
};
inline constexpr std::size_t strikeLimit=256;
struct Match {
    Mission mission=Mission::Outpost;
    Difficulty difficulty=Difficulty::Standard;
    unsigned mapCode=defaultMapCode;
    std::array<Team,2> teams{};
    std::vector<Unit> units;
    std::vector<Building> buildings;
    std::vector<Node> nodes;
    std::uint64_t elapsed=0,statsSince=0; // 0: complete; otherwise first measured tick + 1
    int result=0; // 1 win, -1 loss
    unsigned signalTicks=0; // uninterrupted occupation of at least two signals
    bool autoOpponent=true;
    Id nextId=1;
    unsigned events=0; // transient feedback, not part of simulation state
    std::deque<StrikeEffect> strikes;

    BoardSize board()const{return boardSize(mission);}
    bool inside(Cell p)const{return rts::inside(board(),p);}
    Match(){reset();}
    void reset(Mission selected=Mission::Outpost,Difficulty level=Difficulty::Standard,
               unsigned code=defaultMapCode){
        mission=selected;difficulty=level;
        mapCode=mission==Mission::Skirmish&&code<=maxMapCode?code:defaultMapCode;
        teams={};units.clear();buildings.clear();nodes.clear();elapsed=statsSince=0;result=0;signalTicks=0;nextId=1;autoOpponent=true;events=0;strikes.clear();
        if(mission==Mission::Skirmish){resetSkirmish();return;}
        if(mission==Mission::SignalNetwork){
            for(int owner=0;owner<2;++owner){
                const auto home=homeCell(mission,owner);
                const int dx=owner?-1:1;
                addBuilding(owner,BuildingKind::Core,home,true);
                addUnit(owner,UnitKind::Crew,{home.x+dx,home.y});
                addUnit(owner,UnitKind::Crew,{home.x,home.y-1});
                addUnit(owner,UnitKind::Crew,{home.x,home.y+1});
                addUnit(owner,UnitKind::Guard,{home.x+2*dx,home.y-1});
                addUnit(owner,UnitKind::Guard,{home.x+2*dx,home.y+1});
            }
            nodes={{{6,9},0,260},{{9,11},0,260},{{6,17},3,260},{{9,15},3,260},
                {{10,13},2,260},{{11,16},1,240},{{35,9},0,260},{{32,11},0,260},
                {{35,17},3,260},{{32,15},3,260},{{31,13},2,260},{{30,16},1,240},
                {{16,5},0,220},{{24,5},1,220},{{17,13},2,220},{{24,13},3,220},
                {{16,22},1,220},{{24,22},0,220}};
            teams[0].stock=teams[1].stock={110,32,35,95};
            return;
        }
        if(mission==Mission::TwinCrossings){
            addBuilding(0,BuildingKind::Core,homeCell(mission,0),true);
            addBuilding(1,BuildingKind::Core,homeCell(mission,1),true);
            for(auto p:std::array<Cell,3>{{{7,8},{6,7},{6,9}}})addUnit(0,UnitKind::Crew,p);
            for(auto p:std::array<Cell,3>{{{44,25},{45,24},{45,26}}})addUnit(1,UnitKind::Crew,p);
            addUnit(0,UnitKind::Guard,{8,8});addUnit(1,UnitKind::Guard,{43,25});
            nodes={{{7,4},0,260},{{10,6},0,260},{{9,11},3,260},{{5,12},3,210},
                {{11,8},2,260},{{12,11},1,240},{{44,29},0,260},{{41,27},0,260},
                {{42,22},3,260},{{46,21},3,210},{{40,25},2,260},{{39,22},1,240},
                {{19,8},0,220},{{20,11},1,220},{{31,24},2,220},{{32,21},3,220},
                {{18,18},0,240},{{34,15},0,240},{{20,24},1,220},{{31,8},2,220},
                {{12,18},3,240},{{39,16},3,240}};
            teams[0].stock=teams[1].stock={92,24,28,82};
            return;
        }
        addBuilding(0,BuildingKind::Core,{4,7},true);
        addBuilding(1,BuildingKind::Core,{25,10},true);
        for(auto p:std::array<Cell,3>{{{5,7},{4,6},{4,8}}})addUnit(0,UnitKind::Crew,p);
        for(auto p:std::array<Cell,3>{{{24,10},{25,9},{25,11}}})addUnit(1,UnitKind::Crew,p);
        addUnit(0,UnitKind::Guard,{6,7});addUnit(1,UnitKind::Guard,{23,10});
        // Fixed resources placed by hand for both starting settlements.
        nodes={{ {6,4},0,260 },{{8,5},0,210},{{6,10},3,260},{{8,11},3,210},
               {{9,7},2,200},{{9,9},1,180},{{23,6},0,260},{{21,7},0,210},
               {{23,13},3,260},{{21,14},3,210},{{20,10},2,200},{{20,12},1,180},
               {{12,8},1,180},{{17,9},2,200}};
        if(mission==Mission::SupplyCrossing){
            nodes={{{6,3},0,260},{{8,4},0,210},{{6,11},3,260},{{9,12},3,210},
                   {{9,6},2,200},{{9,9},1,180},{{23,5},0,260},{{21,7},0,210},
                   {{23,13},3,260},{{21,14},3,210},{{20,10},2,200},{{20,12},1,180},
                   {{12,5},3,180},{{17,13},0,200}};
            teams[0].stock={88,20,30,54};
        }else if(mission==Mission::HoldRelay){
            nodes={{{5,3},0,260},{{8,4},0,210},{{6,11},3,260},{{8,12},3,210},
                   {{9,7},2,200},{{9,9},1,180},{{23,6},0,260},{{21,7},0,210},
                   {{23,13},3,260},{{21,14},3,210},{{20,10},2,200},{{20,12},1,180},
                   {{12,8},1,180},{{17,9},2,200}};
            addBuilding(0,BuildingKind::Habitat,{3,9},true);
            addBuilding(0,BuildingKind::Yard,{5,9},true);
            addBuilding(0,BuildingKind::Tower,{8,7},true);
            addUnit(0,UnitKind::Guard,{7,7});addUnit(0,UnitKind::Ranger,{7,8});
            teams[0].tier=2;teams[0].stock={90,35,42,100};
            addBuilding(1,BuildingKind::Habitat,{26,12},true);
            addBuilding(1,BuildingKind::Yard,{24,8},true);
            addUnit(1,UnitKind::Ranger,{22,10});
            teams[1].stock={100,40,28,95};
        }
    }
    void resetSkirmish(){
        for(int owner=0;owner<2;++owner){
            const auto home=homeCell(mission,owner);
            const int forward=owner?-1:1;
            addBuilding(owner,BuildingKind::Core,home,true);
            addUnit(owner,UnitKind::Crew,{home.x+forward,home.y});
            addUnit(owner,UnitKind::Crew,{home.x,home.y-1});
            addUnit(owner,UnitKind::Crew,{home.x,home.y+1});
            addUnit(owner,UnitKind::Guard,{home.x+2*forward,home.y});
        }
        unsigned salt=3;
        for(const auto& site:skirmishResources){
            const auto choice=skirmishNoise(mapCode,salt++);
            const Cell p{site.origin.x+int(choice%unsigned(site.extent.x)),
                         site.origin.y+int((choice>>16)%unsigned(site.extent.y))};
            nodes.push_back({p,site.kind,site.amount});
            nodes.push_back({mirrorSkirmish(p),site.kind,site.amount});
        }
        teams[0].stock=teams[1].stock={92,24,28,82};
    }
    Id addUnit(int owner,UnitKind kind,Cell p){
        Unit u;u.id=nextId++;u.owner=owner;u.kind=kind;u.hp=spec(kind).hp;u.x=float(p.x);u.y=float(p.y);units.push_back(u);return u.id;
    }
    Id addBuilding(int owner,BuildingKind kind,Cell p,bool done){
        Building b;b.id=nextId++;b.owner=owner;b.kind=kind;b.cell=p;
        b.work=done?spec(kind).work:0;b.hp=done?spec(kind).hp:std::max(1,spec(kind).hp/4);
        buildings.push_back(b);return b.id;
    }
    Unit* unit(Id id){for(auto& u:units)if(u.id==id&&u.hp>0)return &u;return nullptr;}
    const Unit* unit(Id id)const{for(auto& u:units)if(u.id==id&&u.hp>0)return &u;return nullptr;}
    Building* building(Id id){for(auto& b:buildings)if(b.id==id&&b.hp>0)return &b;return nullptr;}
    const Building* building(Id id)const{for(auto& b:buildings)if(b.id==id&&b.hp>0)return &b;return nullptr;}
    static constexpr int unitSight(UnitKind kind){return kind==UnitKind::Crew?crewSight:6;}
    static constexpr bool inSight(float x,float y,int radius,Cell tile){
        const float dx=tile.x-x,dy=tile.y-y;
        return dx*dx+dy*dy<=radius*radius;
    }
    template<class Visit>
    bool visitSight(int owner,Visit visit)const{
        for(const auto& u:units)
            if(u.owner==owner&&u.hp>0&&visit(u.x,u.y,unitSight(u.kind)))return true;
        for(const auto& b:buildings)
            if(b.owner==owner&&b.complete()&&visit(float(b.cell.x),float(b.cell.y),4))return true;
        return false;
    }
    bool visibleTo(int owner,Cell tile)const{
        return inside(tile)&&visitSight(owner,[&](float x,float y,int radius){
            return inSight(x,y,radius,tile);
        });
    }
    const Building* buildingAt(Cell p)const{for(auto& b:buildings)if(b.hp>0&&same(b.cell,p))return &b;return nullptr;}
    int nodeAt(Cell p)const{for(std::size_t i=0;i<nodes.size();++i)if(same(nodes[i].cell,p)&&available(int(i)))return int(i);return -1;}
    bool available(int n)const{
        return n>=0&&std::size_t(n)<nodes.size()&&nodes[n].remaining>0&&(!nodes[n].garden||building(nodes[n].garden));
    }
    bool harvestable(int owner,int n)const{
        if(!available(n)||nodes[n].kind>=4)return false;
        if(!nodes[n].garden)return true;
        const auto* b=building(nodes[n].garden);
        return b&&b->owner==owner&&b->complete()&&b->kind==BuildingKind::Garden;
    }
    static bool dropSite(const Building& b,int owner){
        return b.owner==owner&&b.complete()&&(b.kind==BuildingKind::Core||b.kind==BuildingKind::Depot);
    }
    int population(int owner)const{
        return int(std::count_if(units.begin(),units.end(),[&](auto& u){return u.owner==owner&&u.hp>0;}));
    }
    int queued(int owner)const{
        int n=0;for(auto& b:buildings)if(b.owner==owner&&b.hp>0)n+=int(b.queue.size());return n;
    }
    int capacity(int owner)const{
        int n=0;for(auto& b:buildings)if(b.owner==owner&&b.complete())n+=spec(b.kind).capacity;
        return std::min(n,60);
    }
    bool canPay(int owner,const Stock& cost)const{
        for(unsigned i=0;i<4;++i)if(teams[owner].stock[i]<cost[i])return false;
        return true;
    }
    void spend(int owner,unsigned kind,int amount){
        teams[owner].stock[kind]-=amount;teams[owner].stats.add(Stat::Paid,amount,kind);
    }
    void credit(int owner,unsigned kind,int amount,Stat reason){
        teams[owner].stock[kind]+=amount;teams[owner].stats.add(reason,amount,kind);
    }
    void pay(int owner,const Stock& cost){for(unsigned i=0;i<4;++i)spend(owner,i,cost[i]);}
    bool water(Cell p)const{return rts::water(mission,p,mapCode);}
    bool blocked(Cell p)const{return !inside(p)||water(p)||buildingAt(p)||nodeAt(p)>=0;}
    bool occupied(Cell p)const{
        return std::any_of(units.begin(),units.end(),[&](auto& u){return u.hp>0&&distance(u.x,u.y,float(p.x),float(p.y))<0.75f;});
    }
    Cell cell(const Unit& u)const{return {int(std::lround(u.x)),int(std::lround(u.y))};}
    static std::array<Cell,4> neighbors(Cell p){return {{{p.x+1,p.y},{p.x,p.y+1},{p.x-1,p.y},{p.x,p.y-1}}};}
    // Fixed obstacle grid plus optional live crowd occupancy. The latter is
    // advisory for planning; continuous-space checks in walk enforce spacing.
    std::vector<Cell> path(const Unit& u,Cell to,bool adjacent=false,bool crowd=false,const std::vector<Cell>* alternatives=nullptr)const{
        if(!inside(to))return {};
        const auto start=cell(u);if(!inside(start))return {};
        const auto size=board();const int width=size.columns,height=size.rows;
        std::vector<std::uint8_t> grid(width*height);
        auto mark=[&](Cell p){if(inside(p))grid[p.y*width+p.x]=1;};
        for(int y=0;y<height;++y)for(int x=0;x<width;++x)if(water({x,y}))mark({x,y});
        for(const auto& b:buildings)if(b.hp>0)mark(b.cell);
        for(std::size_t i=0;i<nodes.size();++i)if(available(int(i)))mark(nodes[i].cell);
        if(crowd)for(const auto& e:units)if(e.hp>0&&e.id!=u.id){
            const auto c=cell(e);mark(c);
            // A unit between two cell centers can obstruct both centers.
            for(auto n:neighbors(c))if(distance(e.x,e.y,float(n.x),float(n.y))<separation)mark(n);
        }
        if(crowd){
            // Two approaching units may round to the same cell. Reject
            // first edges aimed straight through the other unit instead of
            // repeatedly selecting the same impossible edge.
            for(auto n:neighbors(start))if(inside(n)){
                float d=distance(u.x,u.y,float(n.x),float(n.y));
                if(d>.0001f){
                    const float length=std::min(d,spec(u.kind).speed*step);
                    if(!clearStep(u,u.x+(n.x-u.x)*length/d,u.y+(n.y-u.y)*length/d))mark(n);
                }
            }
        }
        if(adjacent&&!same(start,to))mark(to);
        grid[start.y*width+start.x]=0;
        std::vector<Cell> goals;
        auto tryGoal=[&](Cell p){
            if(!inside(p)||grid[p.y*width+p.x])return;
            // Other units already travelling here have first claim to the
            // interaction slot. They do not block the entire approach route.
            if(crowd&&!same(p,start))for(const auto& e:units)
                if(e.hp>0&&e.id!=u.id&&e.next<e.route.size()&&same(e.route.back(),p))return;
            goals.push_back(p);
        };
        if(alternatives){for(auto p:*alternatives)tryGoal(p);}
        else if(adjacent){for(auto p:neighbors(to))tryGoal(p);}
        else tryGoal(to);
        return aoe::findPathToAny(width,height,grid,start,goals);
    }
    std::vector<Cell> routeFor(const Unit& u,Cell to,bool adjacent=false)const{
        auto route=path(u,to,adjacent,true);
        // A temporarily occupied passage is still reachable. Keep the order
        // and wait/replan rather than discard it or charge resources twice.
        if(route.empty())route=path(u,to,adjacent,false);
        return route;
    }
    bool goalFree(const Unit& u,Cell p)const{
        if(blocked(p))return false;
        for(const auto& e:units)if(e.hp>0&&e.id!=u.id){
            if(distance(e.x,e.y,float(p.x),float(p.y))<.75f)return false;
            if(e.next<e.route.size()&&same(e.route.back(),p))return false;
        }
        return true;
    }
    void setPath(Unit& u,std::vector<Cell> route){
        u.route=std::move(route);u.next=0;
        // A replan starts at the cell containing the unit, not its precise
        // center. Avoid stepping backwards into another unit to align first.
        if(u.route.size()>1&&same(u.route.front(),cell(u)))u.next=1;
    }
    void clearPath(Unit& u){u.route.clear();u.next=0;}
    void idle(Unit& u){
        clearPath(u);u.order=Order::Idle;u.target=0;u.node=u.resumeNode=-1;u.work=u.retry=0;u.patrolOther={};u.waypoints.clear();u.lastSeenTarget.reset();
    }
    bool near(const Unit& u,Cell p)const{return distance(u.x,u.y,float(p.x),float(p.y))<=1.05f;}
    bool moving(const Unit& u)const{return u.next<u.route.size();}
    static bool travelOrder(Order order){return order==Order::Move||order==Order::AttackMove;}
    static Result movementCheck(const Unit& u,Order order,bool append){
        if((order!=Order::Move&&u.kind==UnitKind::Crew)||
           (append&&(order==Order::Patrol||(u.order!=Order::Idle&&!travelOrder(u.order)))))return Result::Invalid;
        if(append&&u.waypoints.size()>=waypointLimit)return Result::QueueFull;
        return Result::Ok;
    }
    Cell movementOrigin(const Unit& u,bool append)const{
        if(append&&travelOrder(u.order))return u.waypoints.empty()?u.goal:u.waypoints.back().goal;
        return cell(u);
    }
    float movementDistance(const Unit& u,Cell to,bool append)const{
        if(!append||!travelOrder(u.order))return distance(u.x,u.y,to.x,to.y);
        const auto from=movementOrigin(u,true);
        return distance(from.x,from.y,to.x,to.y);
    }
    void startMovement(Unit& u,Order order,std::vector<Cell> route){
        u.order=order;u.goal=route.back();u.retry=0;setPath(u,std::move(route));
    }
    Result moveAmong(Unit& u,const std::vector<Cell>& goals,Order order,bool append){
        const auto check=movementCheck(u,order,append);
        if(check!=Result::Ok)return check;
        if(goals.empty())return Result::Blocked;
        std::vector<Cell> route;
        if(append&&travelOrder(u.order)){
            const auto origin=movementOrigin(u,true);
            Unit probe;
            probe.x=float(origin.x);probe.y=float(origin.y);
            // Other units may have moved by the time this leg starts.
            route=path(probe,goals.front(),false,false,&goals);
            if(route.empty())return Result::Blocked;
            u.waypoints.push_back({route.back(),order==Order::AttackMove});
            return Result::Ok;
        }
        route=path(u,goals.front(),false,true,&goals);
        if(route.empty())route=path(u,goals.front(),false,false,&goals);
        if(route.empty())return Result::Blocked;
        const auto start=cell(u);
        idle(u);
        startMovement(u,order,std::move(route));
        if(order==Order::Patrol)u.patrolOther=start;
        return Result::Ok;
    }
    Result move(Id id,Cell to,bool engage=false,bool append=false){
        auto* u=unit(id);if(!u)return Result::NoSelection;
        if(engage&&u->kind==UnitKind::Crew)return Result::Invalid;
        if(blocked(to))return Result::Blocked;
        return moveAmong(*u,{to},engage?Order::AttackMove:Order::Move,append);
    }
    Result patrol(Id id,Cell to){
        auto* u=unit(id);if(!u)return Result::NoSelection;
        if(u->kind==UnitKind::Crew)return Result::Invalid;
        if(same(cell(*u),to)||blocked(to))return Result::Blocked;
        return moveAmong(*u,{to},Order::Patrol,false);
    }
    bool movementSlot(const Unit& u,Cell p,Order order,const std::vector<Cell>& used)const{
        return (order!=Order::Patrol||!same(p,cell(u)))&&goalFree(u,p)&&
            std::none_of(used.begin(),used.end(),[&](Cell other){return same(p,other);});
    }
    Result moveNear(Unit& u,Cell to,Order order,bool append,std::vector<Cell>& used){
        const auto check=movementCheck(u,order,append);
        if(check!=Result::Ok)return check;
        for(int radius=0;radius<=6;++radius){
            std::vector<Cell> goals;
            for(int dy=-radius;dy<=radius;++dy)
                for(int dx=-radius;dx<=radius;++dx){
                    if(std::max(std::abs(dx),std::abs(dy))!=radius)continue;
                    const Cell p{to.x+dx,to.y+dy};
                    if(movementSlot(u,p,order,used))goals.push_back(p);
                }
            if(moveAmong(u,goals,order,append)==Result::Ok){
                used.push_back(u.waypoints.empty()?u.goal:u.waypoints.back().goal);
                return Result::Ok;
            }
        }
        return Result::Blocked;
    }
    Result moveGroup(const std::vector<Id>& ids,Cell to,bool engage=false,bool repeating=false,bool append=false){
        if(!inside(to))return Result::Blocked;
        std::vector<Cell> used;
        std::vector<Id> sorted;
        const auto order=repeating?Order::Patrol:engage?Order::AttackMove:Order::Move;
        for(auto id:ids)if(unit(id)&&std::find(sorted.begin(),sorted.end(),id)==sorted.end())sorted.push_back(id);
        std::sort(sorted.begin(),sorted.end(),[&](Id a,Id b){
            const auto da=movementDistance(*unit(a),to,append),db=movementDistance(*unit(b),to,append);
            return da==db?a<b:da<db;
        });
        Result failure=Result::Blocked;
        for(auto id:sorted){
            auto* u=unit(id);
            const auto result=moveNear(*u,to,order,append,used);
            if(append&&(result==Result::QueueFull||(result==Result::Invalid&&failure==Result::Blocked)))failure=result;
        }
        return used.empty()?failure:Result::Ok;
    }
    Result patrolGroup(const std::vector<Id>& ids,Cell to){return moveGroup(ids,to,true,true);}
    Result stop(Id id){auto* u=unit(id);if(!u)return Result::NoSelection;idle(*u);return Result::Ok;}
    bool validEscortTarget(const Unit& u,Id target)const{
        if(!target||target==u.id||building(target))return false;
        // A vanished unit can still be referenced until the next tick.
        const auto* leader=unit(target);
        for(std::size_t depth=0;leader;++depth){
            if(depth>=units.size()||leader->id==u.id||leader->owner!=u.owner)return false;
            if(leader->order!=Order::Escort)return true;
            leader=unit(leader->target);
        }
        return true;
    }
    Result escort(int owner,Id id,Id target){
        auto* u=unit(id);
        if(!u||u->owner!=owner||u->kind==UnitKind::Crew)return Result::NoSelection;
        if(!unit(target)||!validEscortTarget(*u,target))return Result::Invalid;
        idle(*u);u->order=Order::Escort;u->target=target;
        return Result::Ok;
    }
    Result setStance(int owner,Id id,Stance stance){
        auto* u=unit(id);
        if(!u||u->owner!=owner||u->kind==UnitKind::Crew)return Result::NoSelection;
        if(static_cast<unsigned>(stance)>static_cast<unsigned>(Stance::Passive))return Result::Invalid;
        u->stance=stance;return Result::Ok;
    }
    Result deliverTo(Id id,Id target,int resume=-1){
        auto* u=unit(id);if(!u||u->kind!=UnitKind::Crew||u->cargo<=0)return Result::Invalid;
        const auto* b=building(target);
        if(!b||!dropSite(*b,u->owner))return Result::Invalid;
        auto route=routeFor(*u,b->cell,true);
        if(route.empty())return Result::Blocked;
        idle(*u);u->order=Order::Deliver;u->target=target;u->resumeNode=resume;
        setPath(*u,std::move(route));return Result::Ok;
    }
    Result deliver(Id id,int resume=-1){
        auto* u=unit(id);if(!u||u->kind!=UnitKind::Crew||u->cargo<=0)return Result::Invalid;
        std::vector<Cell> best;Id target=0;
        // Try all depots with a free approach before settling for a
        // crowded one. A shorter but blocked depot should not stall cargo.
        for(bool crowd:{true,false}){
            for(auto& b:buildings)if(dropSite(b,u->owner)){
                auto route=path(*u,b.cell,true,crowd);
                if(!route.empty()&&(best.empty()||route.size()<best.size())){best=std::move(route);target=b.id;}
            }
            if(target)break;
        }
        if(!target)return Result::Blocked;
        idle(*u);u->order=Order::Deliver;u->target=target;u->resumeNode=resume;setPath(*u,std::move(best));return Result::Ok;
    }
    Result gather(Id id,int n){
        auto* u=unit(id);if(!u||u->kind!=UnitKind::Crew)return Result::NoSelection;
        if(!harvestable(u->owner,n))return Result::Invalid;
        if(u->cargo>=8||(u->cargo>0&&u->cargoKind!=int(nodes[n].kind)))return deliver(id,n);
        auto p=routeFor(*u,nodes[n].cell,true);if(p.empty())return Result::Blocked;
        idle(*u);u->order=Order::Gather;u->node=n;setPath(*u,std::move(p));return Result::Ok;
    }
    // Retarget only to the same material currently within this worker's
    // own sight. Do not pick distant resources just because the map knows them.
    int nearbyReplacement(const Unit& u,int previous)const{
        if(previous<0||std::size_t(previous)>=nodes.size())return -1;
        const auto kind=nodes[previous].kind;
        int chosen=-1,best=std::numeric_limits<int>::max();
        for(std::size_t i=0;i<nodes.size();++i){
            const int n=int(i);const auto& node=nodes[i];
            if(n==previous||node.kind!=kind||!harvestable(u.owner,n)||
               distance(u.x,u.y,float(node.cell.x),float(node.cell.y))>crewSight)continue;
            auto route=path(u,node.cell,true,false);
            if(route.empty())continue;
            int busy=0;
            for(const auto& worker:units)if(worker.hp>0&&worker.owner==u.owner&&worker.id!=u.id&&worker.kind==UnitKind::Crew&&
                ((worker.order==Order::Gather&&worker.node==n)||(worker.order==Order::Deliver&&worker.resumeNode==n)))++busy;
            const int score=int(route.size())+4*busy;
            if(score<best){best=score;chosen=n;}
        }
        return chosen;
    }
    bool resumeHarvest(Unit& u,int previous){
        if(harvestable(u.owner,previous)&&gather(u.id,previous)==Result::Ok)return true;
        const int n=nearbyReplacement(u,previous);
        return n>=0&&gather(u.id,n)==Result::Ok;
    }
    void recoverHarvest(Unit& u,int previous){
        if(resumeHarvest(u,previous))return;
        if(u.cargo>0&&deliver(u.id,previous)==Result::Ok)return;
        idle(u);
    }
    Result workAt(Id id,Id target){
        auto* u=unit(id);auto* b=building(target);
        if(!u||u->kind!=UnitKind::Crew)return Result::NoSelection;
        if(!b||b->owner!=u->owner||(b->complete()&&b->hp>=spec(b->kind).hp))return Result::Invalid;
        auto p=routeFor(*u,b->cell,true);if(p.empty())return Result::Blocked;
        idle(*u);u->order=b->complete()?Order::Repair:Order::Build;u->target=target;setPath(*u,std::move(p));return Result::Ok;
    }
    Result cancelConstructionCheck(int owner,Id id)const{
        const auto* b=building(id);
        return b&&b->owner==owner&&b->kind!=BuildingKind::Core&&!b->complete()?Result::Ok:Result::Invalid;
    }
    Stock constructionRefund(int owner,Id id)const{
        Stock refund{};
        if(cancelConstructionCheck(owner,id)!=Result::Ok)return refund;
        const auto* b=building(id);const auto& info=spec(b->kind);
        const int unbuilt=std::clamp(info.work-b->work,0,info.work);
        for(unsigned i=0;i<4;++i)refund[i]=info.cost[i]*unbuilt/std::max(1,info.work);
        return refund;
    }
    Result cancelConstruction(int owner,Id id){
        const auto check=cancelConstructionCheck(owner,id);
        if(check!=Result::Ok)return check;
        const auto refund=constructionRefund(owner,id);
        for(unsigned i=0;i<4;++i)credit(owner,i,refund[i],Stat::Refunded);
        for(auto& u:units)if(u.hp>0&&u.owner==owner&&u.target==id&&
            (u.order==Order::Build||u.order==Order::Repair))idle(u);
        // Remove immediately so saves made while paused contain no dead site.
        buildings.erase(std::remove_if(buildings.begin(),buildings.end(),[&](const Building& b){return b.id==id;}),buildings.end());
        return Result::Ok;
    }
    Result constructionPrerequisites(int owner,BuildingKind kind)const{
        if(owner<0||owner>=int(teams.size())||static_cast<unsigned>(kind)>=buildingSpecs.size())return Result::Invalid;
        if(kind==BuildingKind::Core)return Result::Blocked;
        if(teams[owner].tier<spec(kind).tier)return Result::NeedsTier;
        if(!canPay(owner,spec(kind).cost))return Result::NoFunds;
        if(std::count_if(buildings.begin(),buildings.end(),[&](auto& b){return b.owner==owner&&b.hp>0;})>=80)return Result::Invalid;
        if(kind==BuildingKind::Garden&&nodes.size()+std::count_if(buildings.begin(),buildings.end(),
            [](const auto& b){return b.hp>0&&b.kind==BuildingKind::Garden&&!b.complete();})>=512)return Result::Invalid;
        return Result::Ok;
    }
    Result constructionCheck(Id id,BuildingKind kind,Cell to)const{
        const auto* u=unit(id);if(!u||u->kind!=UnitKind::Crew)return Result::NoSelection;
        if(blocked(to)||occupied(to)||signalSite(to))return Result::Blocked;
        return constructionPrerequisites(u->owner,kind);
    }
    Result construct(Id id,BuildingKind kind,Cell to){
        const auto check=constructionCheck(id,kind,to);
        if(check!=Result::Ok)return check;
        auto* u=unit(id);
        // Check the actual route to a free adjacent construction position
        // with the future footprint blocked before charging the resources.
        auto p=routeFor(*u,to,true);
        if(p.empty())return Result::Blocked;
        // Prevent the route going through the soon-to-be-occupied footprint.
        if(std::any_of(p.begin(),p.end(),[&](Cell q){return same(q,to);})){
            return Result::Blocked;
        }
        int owner=u->owner;const auto newId=addBuilding(owner,kind,to,false);
        pay(owner,spec(kind).cost);
        idle(*u);u->order=Order::Build;u->target=newId;setPath(*u,std::move(p));return Result::Ok;
    }
    Result attack(Id id,Id target,bool requireSight=false){
        auto* u=unit(id);if(!u||u->kind==UnitKind::Crew)return Result::NoSelection;
        auto* enemy=unit(target);auto* b=building(target);
        if((!enemy&&!b)||(enemy&&enemy->owner==u->owner)||(b&&b->owner==u->owner))return Result::Invalid;
        const auto tile=enemy?cell(*enemy):b->cell;
        if(requireSight&&!visibleTo(u->owner,tile))return Result::Invalid;
        idle(*u);u->order=Order::Attack;u->target=target;
        if(requireSight)u->lastSeenTarget=tile;
        return Result::Ok;
    }
    static bool producer(BuildingKind kind){return kind==BuildingKind::Core||kind==BuildingKind::Yard||kind==BuildingKind::MachineShop;}
    bool rallyReachable(const Building& b,Cell to,bool adjacent)const{
        // Ignore temporary occupants: a rally applies to future trainees.
        Unit probe;
        for(auto p:neighbors(b.cell))if(!blocked(p)){
            probe.x=float(p.x);probe.y=float(p.y);
            if(!path(probe,to,adjacent).empty())return true;
        }
        return false;
    }
    Result rallyCheck(int owner,Id id)const{
        const auto* b=building(id);
        return b&&b->owner==owner&&b->complete()&&producer(b->kind)?Result::Ok:Result::NoProducer;
    }
    Result setRally(int owner,Id id,Cell to){
        const auto check=rallyCheck(owner,id);
        if(check!=Result::Ok)return check;
        auto& b=*building(id);
        if(blocked(to)||!rallyReachable(b,to,false))return Result::Blocked;
        b.hasRally=true;b.rally=to;b.rallyNode=-1;
        return Result::Ok;
    }
    Result setResourceRally(int owner,Id id,int node){
        const auto check=rallyCheck(owner,id);
        if(check!=Result::Ok)return check;
        auto& b=*building(id);
        if(b.kind!=BuildingKind::Core||!harvestable(owner,node))return Result::Invalid;
        const auto to=nodes[node].cell;
        if(!rallyReachable(b,to,true))return Result::Blocked;
        b.hasRally=true;b.rally=to;b.rallyNode=node;
        return Result::Ok;
    }
    Result clearRally(int owner,Id id){
        const auto check=rallyCheck(owner,id);
        if(check!=Result::Ok)return check;
        auto& b=*building(id);
        b.hasRally=false;b.rally={};b.rallyNode=-1;
        return Result::Ok;
    }
    Result queueJobCheck(int owner,Id id,std::size_t slot)const{
        const auto* b=building(id);
        return b&&b->owner==owner&&b->complete()&&producer(b->kind)&&slot<b->queue.size()?Result::Ok:Result::Invalid;
    }
    Result cancelJob(int owner,Id id,std::size_t slot){
        const auto check=queueJobCheck(owner,id,slot);
        if(check!=Result::Ok)return check;
        auto* b=building(id);
        const auto& cost=spec(b->queue[slot]).cost;
        for(unsigned i=0;i<4;++i)credit(owner,i,cost[i],Stat::Refunded);
        b->queue.erase(b->queue.begin()+static_cast<std::ptrdiff_t>(slot));
        // Canceling the running job discards its progress. The next job
        // starts from its own full duration; other cancellations preserve it.
        if(slot==0)b->trainRemaining=b->queue.empty()?0:spec(b->queue.front()).train;
        return Result::Ok;
    }
    Result cancelLast(int owner,Id id){
        const auto* b=building(id);
        return !b||b->queue.empty()?Result::Invalid:cancelJob(owner,id,b->queue.size()-1);
    }
    Result prioritizeCheck(int owner,Id id,std::size_t slot)const{
        return slot>1?queueJobCheck(owner,id,slot):Result::Invalid;
    }
    Result prioritizeJob(int owner,Id id,std::size_t slot){
        const auto check=prioritizeCheck(owner,id,slot);
        if(check!=Result::Ok)return check;
        auto* b=building(id);
        const auto job=b->queue[slot];
        b->queue.erase(b->queue.begin()+static_cast<std::ptrdiff_t>(slot));
        b->queue.insert(b->queue.begin()+1,job);
        return Result::Ok;
    }
    bool spawnTileFree(Cell p)const{return !blocked(p)&&!occupied(p);}
    std::optional<Cell> freeSpawn(const Building& b)const{
        for(auto p:neighbors(b.cell))if(spawnTileFree(p))return p;
        return {};
    }
    Cell resourceSpawn(const Building& b,Cell fallback)const{
        if(!harvestable(b.owner,b.rallyNode))return fallback;
        auto best=fallback;
        std::size_t shortest=std::numeric_limits<std::size_t>::max();
        Unit probe;
        for(auto p:neighbors(b.cell))if(spawnTileFree(p)){
            probe.x=float(p.x);probe.y=float(p.y);
            const auto route=path(probe,b.rally,true);
            if(!route.empty()&&route.size()<shortest){
                shortest=route.size();best=p;
            }
        }
        return best;
    }
    ProductionState productionState(const Building& b)const{
        if(!b.complete()||!producer(b.kind))return ProductionState::Unfinished;
        if(b.queue.empty())return ProductionState::Empty;
        if(b.trainRemaining>0)return ProductionState::Training;
        if(population(b.owner)>=capacity(b.owner))return ProductionState::NoCapacity;
        return freeSpawn(b)?ProductionState::Ready:ProductionState::ExitBlocked;
    }
    static int remainingQueueWork(const Building& b){
        int ticks=b.trainRemaining;
        for(std::size_t slot=1;slot<b.queue.size();++slot)ticks+=spec(b.queue[slot]).train;
        return ticks;
    }
    struct TrainingOffer {Result result;Id producer=0;};
    TrainingOffer trainingOffer(int owner,UnitKind kind,Id preferred=0)const{
        if(teams[owner].tier<spec(kind).tier)return {Result::NeedsTier};
        if(population(owner)+queued(owner)>=capacity(owner))return {Result::NoCapacity};
        if(!canPay(owner,spec(kind).cost))return {Result::NoFunds};
        const Building* best=nullptr;bool producer=false,bestStalled=false;int bestWork=0;
        for(const auto& b:buildings)if(b.owner==owner&&b.complete()&&b.kind==spec(kind).producer&&(!preferred||b.id==preferred)){
            producer=true;
            if(b.queue.size()>=3)continue;
            // Prefer a producer with at least one usable exit now, then
            // the least remaining paid work; break ties by stable ID.
            // A blocked producer remains eligible if explicitly chosen or
            // if no other producer has a free exit.
            const bool stalled=!freeSpawn(b);
            const int work=remainingQueueWork(b);
            if(!best||(bestStalled&&!stalled)||(stalled==bestStalled&&(work<bestWork||(work==bestWork&&b.id<best->id)))){
                best=&b;bestWork=work;bestStalled=stalled;
            }
        }
        if(!best)return {producer?Result::QueueFull:Result::NoProducer};
        return {Result::Ok,best->id};
    }
    Result queueUnit(int owner,UnitKind kind,Id preferred=0){
        const auto offer=trainingOffer(owner,kind,preferred);
        if(offer.result!=Result::Ok)return offer.result;
        auto* best=building(offer.producer);
        pay(owner,spec(kind).cost);if(best->queue.empty())best->trainRemaining=spec(kind).train;
        best->queue.push_back(kind);return Result::Ok;
    }
    struct BatchOffer {unsigned accepted=0;Result limit=Result::Invalid;Stock cost{};};
    BatchOffer trainingBatchOffer(int owner,UnitKind kind,unsigned requested,Id preferred=0)const{
        if(owner<0||owner>=2||unsigned(kind)>=unitSpecs.size()||!requested||requested>3||result)return {};
        const auto first=trainingOffer(owner,kind,preferred);
        if(first.result!=Result::Ok)return {0,first.result,{}};
        const auto& t=teams[owner];const auto& price=spec(kind).cost;
        const unsigned capacityJobs=unsigned(std::max(0,capacity(owner)-population(owner)-queued(owner)));
        unsigned funds=requested;
        for(unsigned i=0;i<4;++i)if(price[i]>0)funds=std::min(funds,unsigned(t.stock[i]/price[i]));
        unsigned slots=0;
        for(const auto& b:buildings)if(b.owner==owner&&b.complete()&&b.kind==spec(kind).producer&&(!preferred||preferred==b.id))
            slots+=unsigned(3-b.queue.size());
        BatchOffer offer;offer.accepted=std::min({requested,capacityJobs,funds,slots});
        offer.limit=offer.accepted==requested?Result::Ok:capacityJobs==offer.accepted?Result::NoCapacity:
            funds==offer.accepted?Result::NoFunds:Result::QueueFull;
        for(unsigned i=0;i<4;++i)offer.cost[i]=price[i]*int(offer.accepted);
        return offer;
    }
    BatchOffer queueTrainingBatch(int owner,UnitKind kind,unsigned requested,Id preferred=0){
        const auto offer=trainingBatchOffer(owner,kind,requested,preferred);
        BatchOffer actual;actual.limit=offer.limit;
        for(unsigned i=0;i<offer.accepted;++i){
            const auto next=queueUnit(owner,kind,preferred);
            if(next!=Result::Ok){actual.limit=next;break;}
            ++actual.accepted;for(unsigned j=0;j<4;++j)actual.cost[j]+=spec(kind).cost[j];
        }
        return actual;
    }
    Stock researchCost(int owner,Research kind)const{
        return owner>=0&&owner<2&&validResearch(kind)?researchPrice(teams[owner].levels(),kind):Stock{};
    }
    static constexpr int researchDuration(Research kind){return kind==Research::None?0:kind==Research::Tier?240:180;}
    Result researchCheck(int owner,Research kind)const{
        if(owner<0||owner>=2||!validResearch(kind))return Result::Invalid;
        const auto& t=teams[owner];
        if(t.research!=Research::None)return Result::Invalid;
        if(!researchAllowed(t.levels(),kind))return kind==Research::Tier?Result::Invalid:Result::NeedsTier;
        return canPay(owner,researchCost(owner,kind))?Result::Ok:Result::NoFunds;
    }
    // Kept as an immediate-only engine API for the AI and original callers.
    Result startResearch(int owner,Research kind){
        const auto check=researchCheck(owner,kind);if(check!=Result::Ok)return check;
        pay(owner,researchCost(owner,kind));auto& t=teams[owner];
        t.research=kind;t.researchRemaining=researchDuration(kind);return Result::Ok;
    }
    static std::size_t researchJobs(const Team& t){
        return t.research==Research::None?0:1+t.researchQueue.size();
    }
    static Research researchJob(const Team& t,std::size_t slot){
        if(slot==0)return t.research;
        return slot<=t.researchQueue.size()?t.researchQueue[slot-1]:Research::None;
    }
    static TechLevels projectedLevels(const Team& t,std::size_t jobs=researchJobLimit){
        auto levels=t.levels();
        for(std::size_t slot=0;slot<std::min(jobs,researchJobs(t));++slot)
            applyResearch(levels,researchJob(t,slot));
        return levels;
    }
    struct ResearchOffer {Result result=Result::Invalid;Stock cost{};int targetLevel=0,waitTicks=0;};
    ResearchOffer researchOffer(int owner,Research kind)const{
        if(owner<0||owner>=2||!validResearch(kind)||result)return {};
        const auto& t=teams[owner];const auto future=projectedLevels(t);
        ResearchOffer offer;offer.cost=researchPrice(future,kind);
        offer.targetLevel=researchLevel(future,kind)+1;
        offer.waitTicks=t.researchRemaining;
        for(auto pending:t.researchQueue)offer.waitTicks+=researchDuration(pending);
        if(!researchAllowed(future,kind))offer.result=kind==Research::Tier?Result::Invalid:Result::NeedsTier;
        else if(researchJobs(t)>=researchJobLimit)offer.result=Result::QueueFull;
        else offer.result=canPay(owner,offer.cost)?Result::Ok:Result::NoFunds;
        return offer;
    }
    Result queueResearch(int owner,Research kind){
        const auto offer=researchOffer(owner,kind);if(offer.result!=Result::Ok)return offer.result;
        auto& t=teams[owner];pay(owner,offer.cost);
        if(t.research==Research::None){t.research=kind;t.researchRemaining=researchDuration(kind);}
        else t.researchQueue.push_back(kind);
        return Result::Ok;
    }
    static Stock researchReserved(const Team& t,std::size_t from=0){
        Stock paid{};auto levels=t.levels();
        for(std::size_t slot=0;slot<researchJobs(t);++slot){
            const auto kind=researchJob(t,slot);
            if(slot>=from){
                const auto cost=researchPrice(levels,kind);
                for(unsigned i=0;i<4;++i)paid[i]+=cost[i];
            }
            applyResearch(levels,kind);
        }
        return paid;
    }
    // Cancel a suffix to avoid repricing already-paid jobs or breaking a
    // later prerequisite. Earlier jobs keep their exact price and progress.
    Result cancelResearch(int owner,std::size_t from){
        if(owner<0||owner>=2||result)return Result::Invalid;
        auto& t=teams[owner];if(from>=researchJobs(t))return Result::Invalid;
        const auto refund=researchReserved(t,from);
        for(unsigned i=0;i<4;++i)credit(owner,i,refund[i],Stat::Refunded);
        if(!from){t.research=Research::None;t.researchRemaining=0;t.researchQueue.clear();}
        else t.researchQueue.resize(from-1);
        return Result::Ok;
    }
    static bool validResearchQueue(const Team& t){
        if(t.researchQueue.size()>=researchJobLimit)return false;
        if(t.research==Research::None)return t.researchQueue.empty()&&t.researchRemaining==0;
        if(!validResearch(t.research)||t.researchRemaining<=0||t.researchRemaining>researchDuration(t.research))return false;
        auto levels=t.levels();
        for(std::size_t slot=0;slot<researchJobs(t);++slot){
            const auto kind=researchJob(t,slot);if(!researchAllowed(levels,kind))return false;
            applyResearch(levels,kind);
        }
        return true;
    }
    Stock trainingReserved(int owner)const{
        Stock paid{};if(owner<0||owner>=2)return paid;
        for(const auto& b:buildings)if(b.hp>0&&b.owner==owner)
            for(auto kind:b.queue)for(unsigned i=0;i<4;++i)paid[i]+=spec(kind).cost[i];
        return paid;
    }
    void hit(Id id,int amount){
        if(auto* u=unit(id)){
            u->hp=std::max(0,u->hp-std::max(1,amount-teams[u->owner].armor));
            if(!u->hp)teams[u->owner].stats.add(Stat::Lost);
        }else if(auto* b=building(id)){
            b->hp=std::max(0,b->hp-amount);
            if(!b->hp)teams[b->owner].stats.add(Stat::StructuresLost);
        }
    }
    bool targetPosition(Id id,float& x,float& y)const{
        if(auto* u=unit(id)){x=u->x;y=u->y;return true;}
        if(auto* b=building(id)){x=float(b->cell.x);y=float(b->cell.y);return true;}
        return false;
    }
    bool attackPosition(const Unit& u,float& x,float& y)const{
        float targetX=0,targetY=0;
        if(!targetPosition(u.target,targetX,targetY))return false;
        const Cell tile{int(std::lround(targetX)),int(std::lround(targetY))};
        if(u.lastSeenTarget&&!visibleTo(u.owner,tile))return false;
        x=targetX;y=targetY;return true;
    }
    bool strike(Id source,int owner,StrikeKind kind,float x,float y,Id target,int amount){
        float tx=0,ty=0;
        if(amount<=0||!targetPosition(target,tx,ty))return false;
        const auto* u=unit(target);const auto* b=building(target);
        const int before=u?u->hp:b->hp;
        hit(target,amount);
        const auto* liveUnit=unit(target);const auto* liveBuilding=building(target);
        const int after=liveUnit?liveUnit->hp:liveBuilding?liveBuilding->hp:0;
        if(after>=before)return false;
        if(owner>=0&&owner<2&&owner!=(u?u->owner:b->owner)){
            auto& stats=teams[owner].stats;
            stats.add(Stat::Damage,before-after);
            if(!after)stats.add(u?Stat::Defeated:Stat::StructuresDestroyed);
        }
        if(strikes.size()>=strikeLimit)strikes.pop_front();
        strikes.push_back({source,target,owner,before-after,kind,x,y,tx,ty,after==0,b!=nullptr,elapsed});
        if(owner==0)events|=Strike;
        return true;
    }
    const StrikeEffect* lastStrike(Id source)const{
        for(auto it=strikes.rbegin();it!=strikes.rend();++it)if(it->source==source)return &*it;
        return nullptr;
    }
    void pruneStrikes(){
        strikes.erase(std::remove_if(strikes.begin(),strikes.end(),[&](const StrikeEffect& e){
            return elapsed<e.tick||elapsed-e.tick>=e.lifetime();
        }),strikes.end());
    }
    static constexpr float separation=.58f;
    bool clearStep(const Unit& u,float x,float y)const{
        const float dx=x-u.x,dy=y-u.y;
        const float lengthSquared=dx*dx+dy*dy;
        if(lengthSquared==0)return true;
        for(const auto& e:units)if(e.hp>0&&e.id!=u.id){
            const float ex=e.x-u.x,ey=e.y-u.y;
            const float projection=ex*dx+ey*dy;
            const float before=ex*ex+ey*ey;
            if(before<separation*separation){
                // Units overlapping in an older save can move apart.
                if(projection>0)return false;
                continue;
            }
            const float t=std::clamp(projection/lengthSquared,0.f,1.f);
            const float nearestX=ex-t*dx,nearestY=ey-t*dy;
            if(nearestX*nearestX+nearestY*nearestY<separation*separation)return false;
        }
        return true;
    }
    static constexpr float escortRadius=2.5f;
    bool escortSlot(Cell p,const Unit& leader)const{
        const auto center=cell(leader);
        const auto steps=std::abs(p.x-center.x)+std::abs(p.y-center.y);
        if(steps<1||steps>2||blocked(p)||(moving(leader)&&same(p,leader.route[leader.next])))return false;
        if(steps==1)return true;
        // A nearby tile across a wall or shoreline cannot protect the leader.
        for(const auto edge:neighbors(center))
            if(std::abs(p.x-edge.x)+std::abs(p.y-edge.y)==1&&!blocked(edge))return true;
        return false;
    }
    std::vector<Cell> escortRoute(const Unit& u,const Unit& leader,bool fallback)const{
        const auto center=cell(leader);
        std::vector<Cell> goals;
        for(int y=center.y-2;y<=center.y+2;++y)
            for(int x=center.x-2;x<=center.x+2;++x){
                const Cell p{x,y};
                if(distance(leader.x,leader.y,x,y)<=escortRadius&&escortSlot(p,leader))goals.push_back(p);
            }
        if(goals.empty())return {};
        auto route=path(u,center,true,true,&goals);
        if(route.empty()&&fallback)route=path(u,center,true,false,&goals);
        return route;
    }
    void replanCrowd(Unit& u){
        if((elapsed+u.id)%8)return;
        Cell goal=u.goal;bool adjacent=false;
        if(u.order==Order::Gather){
            if(!harvestable(u.owner,u.node))return;
            goal=nodes[u.node].cell;adjacent=true;
        }else if(u.order==Order::Attack){
            float x=0,y=0;
            if(attackPosition(u,x,y)){
                auto route=attackRoute(u,x,y,false);
                if(!route.empty())setPath(u,std::move(route));
                return;
            }
            if(!u.lastSeenTarget)return;
            goal=*u.lastSeenTarget;adjacent=blocked(goal);
        }else if(u.order==Order::Escort){
            if(const auto* leader=unit(u.target)){
                auto route=escortRoute(u,*leader,false);
                if(!route.empty())setPath(u,std::move(route));
            }
            return;
        }else if(u.order==Order::Build||u.order==Order::Repair||u.order==Order::Deliver){
            float x=0,y=0;if(!targetPosition(u.target,x,y))return;
            goal={int(std::lround(x)),int(std::lround(y))};adjacent=true;
        }
        auto route=path(u,goal,adjacent,true);
        if(!route.empty())setPath(u,std::move(route));
    }
    void walk(Unit& u){
        float budget=spec(u.kind).speed*step;
        while(moving(u)&&budget>0.0001f){
            const auto p=u.route[u.next];
            if(blocked(p)&&!same(p,cell(u))){clearPath(u);u.retry=0;break;}
            float d=distance(u.x,u.y,float(p.x),float(p.y));
            if(d<.0001f){++u.next;continue;}
            const float stepLength=std::min(d,budget);
            const float nx=d<=budget?float(p.x):u.x+(p.x-u.x)*stepLength/d;
            const float ny=d<=budget?float(p.y):u.y+(p.y-u.y)*stepLength/d;
            const Cell stepCell{int(std::lround(nx)),int(std::lround(ny))};
            if((blocked(stepCell)&&!same(stepCell,cell(u)))||!clearStep(u,nx,ny)){
                replanCrowd(u);
                break;
            }
            u.x=nx;u.y=ny;budget-=stepLength;
            if(d<=stepLength)++u.next;else break;
        }
    }
    Id inRangeTarget(const Unit& u,bool includeBuildings)const{
        float best=spec(u.kind).range;Id target=0;
        for(const auto& e:units)if(e.owner!=u.owner&&e.hp>0){
            const float d=distance(u.x,u.y,e.x,e.y);
            if(d<=best){best=d;target=e.id;}
        }
        if(!target&&includeBuildings)for(const auto& b:buildings)if(b.owner!=u.owner&&b.hp>0){
            const float d=distance(u.x,u.y,float(b.cell.x),float(b.cell.y));
            if(d<=best){best=d;target=b.id;}
        }
        return target;
    }
    void fire(Unit& u,Id target){
        if(!target||u.cooldown)return;
        const auto& info=spec(u.kind);
        if(!strike(u.id,u.owner,strikeKind(u.kind),u.x,u.y,target,info.damage+teams[u.owner].power*2))return;
        u.cooldown=info.interval;u.flash=6;u.visualTarget=target;
    }
    // Use the target's actual position: a neighboring cell on the far side
    // of a moving target can be outside melee range.
    std::vector<Cell> attackRoute(const Unit& u,float x,float y,bool fallback=true)const{
        const Cell target{int(std::lround(x)),int(std::lround(y))};
        const float range=spec(u.kind).range;
        const auto size=board();
        std::vector<Cell> goals;
        for(int py=std::max(0,int(std::ceil(y-range)));py<=std::min(size.rows-1,int(std::floor(y+range)));++py)
            for(int px=std::max(0,int(std::ceil(x-range)));px<=std::min(size.columns-1,int(std::floor(x+range)));++px){
                const Cell p{px,py};
                if(!same(p,target)&&distance(x,y,float(px),float(py))<=range)goals.push_back(p);
            }
        auto route=path(u,target,true,true,&goals);
        if(route.empty()&&fallback)route=path(u,target,true,false,&goals);
        return route;
    }
    void investigateAttack(Unit& u){
        if(!u.lastSeenTarget||inSight(u.x,u.y,unitSight(u.kind),*u.lastSeenTarget)){
            idle(u);return;
        }
        if(u.retry)return;
        const auto tile=*u.lastSeenTarget;
        auto route=routeFor(u,tile,blocked(tile));
        if(route.empty()){idle(u);return;}
        setPath(u,std::move(route));u.retry=10;
    }
    void attackTick(Unit& u){
        float x=0,y=0;
        if(!attackPosition(u,x,y)){investigateAttack(u);return;}
        if(u.lastSeenTarget)u.lastSeenTarget=Cell{int(std::lround(x)),int(std::lround(y))};
        const auto& info=spec(u.kind);
        if(distance(u.x,u.y,x,y)<=info.range){
            clearPath(u);fire(u,u.target);
        }else if(!u.retry){
            auto route=attackRoute(u,x,y);setPath(u,std::move(route));u.retry=10;
        }
    }
    void escortTick(Unit& u){
        const auto* leader=unit(u.target);
        if(!leader){idle(u);return;}
        if(distance(u.x,u.y,leader->x,leader->y)<=escortRadius&&escortSlot(cell(u),*leader)){
            clearPath(u);u.retry=0;
            fire(u,inRangeTarget(u,false));
            return;
        }
        if(!u.retry){
            setPath(u,escortRoute(u,*leader,true));
            u.retry=10;
        }
        walk(u);
    }
    void completeBuilding(Building& b){
        teams[b.owner].stats.add(Stat::Built);
        if(b.owner==0)events|=Completed;
        if(b.kind==BuildingKind::Garden)nodes.push_back({b.cell,3,180,b.id});
    }
    void finishMovement(Unit& u){
        while(!u.waypoints.empty()){
            const auto waypoint=u.waypoints.front();
            u.waypoints.erase(u.waypoints.begin());
            if(blocked(waypoint.goal))continue;
            auto route=routeFor(u,waypoint.goal);
            if(route.empty())continue;
            startMovement(u,waypoint.engage?Order::AttackMove:Order::Move,std::move(route));
            return;
        }
        idle(u);
    }
    void unitTick(Unit& u){
        if(u.hp<=0)return;
        if(u.cooldown>0)--u.cooldown;
        if(u.retry>0)--u.retry;
        if(u.flash>0)--u.flash;
        if(u.order==Order::Attack){attackTick(u);walk(u);return;}
        if(u.order==Order::Escort){escortTick(u);return;}
        if(u.order==Order::Idle&&u.kind!=UnitKind::Crew){
            // Stances govern automatic idle fire only. Manual attack,
            // attack-move and patrol are explicit commands and take precedence.
            if(u.stance!=Stance::Passive)fire(u,inRangeTarget(u,u.stance==Stance::Assault));
            return;
        }
        if(u.order==Order::AttackMove||u.order==Order::Patrol){
            if(const auto target=inRangeTarget(u,true)){fire(u,target);return;}
        }
        walk(u);
        if(u.order==Order::Patrol){
            if(!moving(u)){
                // Keep the patrol if the destination becomes temporarily
                // inaccessible. A new command or STOP explicitly cancels it.
                if(distance(u.x,u.y,float(u.goal.x),float(u.goal.y))<.001f){
                    std::swap(u.goal,u.patrolOther);u.retry=0;
                }
                if(!u.retry){
                    if(!blocked(u.goal))setPath(u,routeFor(u,u.goal));
                    u.retry=10;
                }
            }
            return;
        }
        if(travelOrder(u.order)){
            if(!moving(u)){
                if(same(cell(u),u.goal)){finishMovement(u);}
                else if(!u.retry){
                    auto p=routeFor(u,u.goal);if(p.empty())finishMovement(u);else setPath(u,std::move(p));
                }
            }
            return;
        }
        if(u.order==Order::Gather){
            const int n=u.node;
            if(!harvestable(u.owner,n)){recoverHarvest(u,n);return;}
            auto& node=nodes[n];
            if(near(u,node.cell)){
                clearPath(u);
                if(++u.work>=std::max(4,10-teams[u.owner].logistics*2)){
                    u.work=0;--node.remaining;++u.cargo;u.cargoKind=int(node.kind);
                    if(u.cargo>=8){
                        const int next=node.remaining==0?nearbyReplacement(u,n):-1;
                        if(deliver(u.id,next>=0?next:n)!=Result::Ok)idle(u);
                    }else if(node.remaining==0)recoverHarvest(u,n);
                }
            }else if(!moving(u)&&!u.retry){
                auto route=routeFor(u,node.cell,true);
                if(route.empty())recoverHarvest(u,n);
                else{setPath(u,std::move(route));u.retry=10;}
            }
            return;
        }
        if(u.order==Order::Deliver){
            auto* b=building(u.target);
            if(!b||!dropSite(*b,u.owner)){
                int resume=u.resumeNode;if(deliver(u.id,resume)!=Result::Ok)idle(u);return;
            }
            if(near(u,b->cell)){
                int n=u.resumeNode;
                if(u.cargo>0&&u.cargoKind>=0){credit(u.owner,unsigned(u.cargoKind),u.cargo,Stat::Delivered);}
                u.cargo=0;u.cargoKind=-1;idle(u);
                if(n>=0)resumeHarvest(u,n);
            }else if(!moving(u)&&!u.retry){
                auto route=routeFor(u,b->cell,true);
                if(route.empty()){
                    const int resume=u.resumeNode;
                    if(deliver(u.id,resume)!=Result::Ok)idle(u);
                }else{setPath(u,std::move(route));u.retry=10;}
            }
            return;
        }
        if(u.order==Order::Build||u.order==Order::Repair){
            auto* b=building(u.target);
            if(!b){idle(u);return;}
            if(!near(u,b->cell)){if(!moving(u)&&!u.retry){setPath(u,routeFor(u,b->cell,true));u.retry=10;}return;}
            clearPath(u);
            const auto& s=spec(b->kind);
            if(u.order==Order::Build){
                if(b->complete()){idle(u);return;}
                const int start=s.hp/4;
                const int before=start+(s.hp-start)*b->work/std::max(1,s.work);
                ++b->work;
                const int after=start+(s.hp-start)*b->work/std::max(1,s.work);
                b->hp=std::min(s.hp,b->hp+after-before);
                if(b->complete()){completeBuilding(*b);idle(u);}
            }else if(b->hp>=s.hp||teams[u.owner].stock[0]<=0){idle(u);}
            else if(++u.work>=hz){u.work=0;spend(u.owner,0,1);b->hp=std::min(s.hp,b->hp+8);}
        }
    }
    // Original logistics rules: one exchange consumes a fixed lot with a
    // fee; each completed station has its own cooldown. No queued stock,
    // pending research or opponent-owned station can be spent.
    static constexpr int tradeCooldown=5*hz,clinicCooldown=hz,clinicHeal=6;
    static constexpr float clinicRadius=3.f;
    struct TradeOffer {Result result=Result::Invalid;Id station=0;int paid=0,received=0,wait=0;};
    TradeOffer tradeOffer(int owner,unsigned from,unsigned to,int amount,Id preferred=0)const{
        TradeOffer offer;
        if(result||owner<0||owner>=int(teams.size())||from>=4||to>=4||from==to||(amount!=10&&amount!=30))return offer;
        offer.paid=amount;offer.received=amount*3/5;
        const Building* station=nullptr;
        for(const auto& b:buildings)if((!preferred||b.id==preferred)&&b.owner==owner&&b.kind==BuildingKind::Exchange&&b.complete()){
            if(!station||b.cooldown<station->cooldown||(b.cooldown==station->cooldown&&b.id<station->id))station=&b;
        }
        if(!station){offer.result=Result::NoProducer;return offer;}
        offer.station=station->id;offer.wait=station->cooldown;
        if(offer.wait){offer.result=Result::CoolingDown;return offer;}
        if(teams[owner].stock[from]<amount){offer.result=Result::NoFunds;return offer;}
        if(teams[owner].stock[to]>10000000-offer.received)return offer;
        offer.result=Result::Ok;return offer;
    }
    Result trade(int owner,unsigned from,unsigned to,int amount,Id preferred=0){
        auto check=tradeOffer(owner,from,to,amount,preferred);
        if(check.result!=Result::Ok)return check.result;
        spend(owner,from,check.paid);credit(owner,to,check.received,Stat::TradeIn);
        building(check.station)->cooldown=tradeCooldown;
        if(owner==0)events|=Completed;
        return Result::Ok;
    }
    bool hasClinic(int owner)const{
        return std::any_of(buildings.begin(),buildings.end(),[&](const Building& b){
            return b.owner==owner&&b.kind==BuildingKind::Clinic&&b.complete();
        });
    }
    bool clinicNear(int owner,float x,float y)const{
        return std::any_of(buildings.begin(),buildings.end(),[&](const Building& b){
            return b.owner==owner&&b.kind==BuildingKind::Clinic&&b.complete()&&
                distance(x,y,float(b.cell.x),float(b.cell.y))<=clinicRadius;
        });
    }
    // Send only wounded combatants, using reachable distinct cells within
    // a treatment radius. Moving here is a normal order, not teleportation.
    unsigned evacuate(int owner,const std::vector<Id>& ids){
        if(result||owner<0||owner>=int(teams.size()))return 0;
        std::vector<Id> sorted=ids;std::sort(sorted.begin(),sorted.end());
        sorted.erase(std::unique(sorted.begin(),sorted.end()),sorted.end());
        std::vector<Cell> used;unsigned accepted=0;
        for(auto id:sorted){
            auto* u=unit(id);
            if(!u||u->owner!=owner||u->kind==UnitKind::Crew||u->hp>=spec(u->kind).hp)continue;
            std::vector<Cell> goals;
            for(const auto& b:buildings)if(b.owner==owner&&b.kind==BuildingKind::Clinic&&b.complete()){
                for(int dy=-2;dy<=2;++dy)for(int dx=-2;dx<=2;++dx){
                    const Cell p{b.cell.x+dx,b.cell.y+dy};
                    if(dx*dx+dy*dy>4||blocked(p)||(!same(p,cell(*u))&&occupied(p))||
                       std::any_of(used.begin(),used.end(),[&](Cell q){return same(p,q);}))continue;
                    goals.push_back(p);
                }
            }
            if(goals.empty())continue;
            auto route=path(*u,goals.front(),false,true,&goals);
            if(route.empty())route=path(*u,goals.front(),false,false,&goals);
            if(route.empty())continue;
            const auto target=route.back();idle(*u);u->order=Order::Move;u->goal=target;
            setPath(*u,std::move(route));used.push_back(target);++accepted;
        }
        return accepted;
    }
    void healAt(Building& b){
        if(b.cooldown||teams[b.owner].stock[3]<=0)return;
        Unit* chosen=nullptr;
        for(auto& u:units)if(u.hp>0&&u.owner==b.owner&&u.hp<spec(u.kind).hp&&
            distance(u.x,u.y,float(b.cell.x),float(b.cell.y))<=clinicRadius){
            // Lowest health fraction, stable id tie. A full or enemy unit
            // is never charged for and no casualty can be resurrected.
            const int a=chosen?u.hp*spec(chosen->kind).hp:0;
            const int c=chosen?chosen->hp*spec(u.kind).hp:1;
            if(!chosen||a<c||(a==c&&u.id<chosen->id))chosen=&u;
        }
        if(chosen){
            spend(b.owner,3,1);chosen->hp=std::min(spec(chosen->kind).hp,chosen->hp+clinicHeal);
            b.cooldown=clinicCooldown;
        }
    }
    void buildingTick(Building& b){
        if(!b.complete())return;
        if(b.cooldown>0)--b.cooldown;
        if(b.kind==BuildingKind::Clinic)healAt(b);
        if(b.kind==BuildingKind::Tower&&!b.cooldown){
            Id target=0;float best=4.5f;
            for(auto& u:units)if(u.owner!=b.owner&&u.hp>0){
                float d=distance(u.x,u.y,float(b.cell.x),float(b.cell.y));if(d<=best){best=d;target=u.id;}
            }
            if(target&&strike(b.id,b.owner,StrikeKind::Tower,float(b.cell.x),float(b.cell.y),target,10+teams[b.owner].power)){
                b.cooldown=24;b.visualTarget=target;
            }
        }
        if(b.queue.empty())return;
        if(b.trainRemaining>0)--b.trainRemaining;
        if(b.trainRemaining>0||population(b.owner)>=capacity(b.owner))return;
        if(auto p=freeSpawn(b)){
            const auto kind=b.queue.front();
            const auto exit=b.rallyNode>=0?resourceSpawn(b,*p):*p;
            const Id spawned=addUnit(b.owner,kind,exit);teams[b.owner].stats.add(Stat::Trained);b.queue.pop_front();if(b.owner==0)events|=Completed;
            if(b.rallyNode>=0)resumeHarvest(*unit(spawned),b.rallyNode);
            else if(b.hasRally)moveGroup({spawned},b.rally);
            b.trainRemaining=b.queue.empty()?0:spec(b.queue.front()).train;return;
        }
        // Keep the finished job reserved until a spawn tile becomes free.
    }
    void researchTick(Team& t){
        if(t.research==Research::None||--t.researchRemaining>0)return;
        auto levels=t.levels();applyResearch(levels,t.research);t.levels(levels);t.stats.add(Stat::ResearchDone);
        t.research=Research::None;t.researchRemaining=0;
        if(!t.researchQueue.empty()){
            t.research=t.researchQueue.front();t.researchQueue.pop_front();
            t.researchRemaining=researchDuration(t.research);
        }
        if(&t==&teams[0])events|=Completed;
    }
    bool hasBuilding(int owner,BuildingKind kind)const{
        return std::any_of(buildings.begin(),buildings.end(),[&](auto& b){return b.owner==owner&&b.kind==kind&&b.hp>0;});
    }
    Id core(int owner)const{
        for(auto& b:buildings)if(b.owner==owner&&b.kind==BuildingKind::Core&&b.hp>0)return b.id;
        return 0;
    }
    int completeDepots()const{
        return int(std::count_if(buildings.begin(),buildings.end(),[](const Building& b){
            return b.owner==0&&b.kind==BuildingKind::Depot&&b.complete();
        }));
    }
    bool signalSite(Cell p)const{
        return mission==Mission::SignalNetwork&&std::any_of(signalCells.begin(),signalCells.end(),[&](Cell c){return same(c,p);});
    }
    template<class Known>
    SignalState knownSignalState(unsigned i,Known known)const{
        if(mission!=Mission::SignalNetwork||i>=signalCells.size())return SignalState::Neutral;
        const auto c=signalCells[i];bool friendly=false,hostile=false;
        for(const auto& u:units)if(u.hp>0&&u.kind!=UnitKind::Crew&&distance(u.x,u.y,c.x,c.y)<=signalRadius){
            if(u.owner==0)friendly=true;else if(u.owner==1&&known(u.x,u.y))hostile=true;
        }
        return friendly?(hostile?SignalState::Contested:SignalState::Friendly):(hostile?SignalState::Hostile:SignalState::Neutral);
    }
    SignalState signalState(unsigned i)const{
        return knownSignalState(i,[](float,float){return true;});
    }
    unsigned controlledSignals()const{
        unsigned n=0;for(unsigned i=0;i<signalCells.size();++i)if(signalState(i)==SignalState::Friendly)++n;
        return n;
    }
    void updateSignals(){
        if(mission==Mission::SignalNetwork)signalTicks=controlledSignals()>=2?std::min(signalTicks+1,signalHoldTicks):0;
    }
    bool objectiveMet()const{
        if(mission==Mission::SignalNetwork)return signalTicks>=signalHoldTicks;
        if(mission==Mission::SupplyCrossing)return completeDepots()>=2&&teams[0].stock[3]>=supplyGoal;
        if(mission==Mission::HoldRelay)return elapsed>=std::uint64_t(relaySeconds)*hz;
        return false;
    }
    int outcome()const{
        if(!core(0))return -1;
        if(!core(1)||objectiveMet())return 1;
        return 0;
    }
    bool keepsExit(Cell site)const{
        for(const auto& b:buildings)if(b.owner==1&&b.hp>0&&producer(b.kind)){
            int free=0;
            for(auto p:neighbors(b.cell))if(!blocked(p)&&!same(p,site))++free;
            if(free==0&&distance(float(site.x),float(site.y),float(b.cell.x),float(b.cell.y))<=1.01f)return false;
        }
        return true;
    }
    bool aiBuild(Id id,BuildingKind kind,Cell base={-1,-1}){
        if(!inside(base))base=homeCell(mission,1);
        auto* u=unit(id);if(!u||!canPay(u->owner,spec(kind).cost)||teams[u->owner].tier<spec(kind).tier)return false;
        for(int radius=1;radius<=5;++radius)for(int y=base.y-radius;y<=base.y+radius;++y)
            for(int x=base.x-radius;x<=base.x+radius;++x){
                if(std::max(std::abs(x-base.x),std::abs(y-base.y))!=radius)continue;
                if(difficulty==Difficulty::Veteran&&!keepsExit({x,y}))continue;
                if(construct(id,kind,{x,y})==Result::Ok)return true;
            }
        return false;
    }
    bool assignedTo(Id id,Order order)const{
        return std::any_of(units.begin(),units.end(),[&](const Unit& u){
            return u.owner==1&&u.hp>0&&u.order==order&&u.target==id;
        });
    }
    void veteranResearch(){
        auto& t=teams[1];
        if(t.research!=Research::None||elapsed<40u*hz)return;
        if(t.tier==1){startResearch(1,Research::Tier);return;}
        if(t.logistics==0&&startResearch(1,Research::Logistics)==Result::Ok)return;
        if(t.power==0&&startResearch(1,Research::Power)==Result::Ok)return;
        if(elapsed>=120u*hz&&t.tier==2&&startResearch(1,Research::Tier)==Result::Ok)return;
        if(t.armor<t.tier&&startResearch(1,Research::Armor)==Result::Ok)return;
        if(t.power<t.tier)startResearch(1,Research::Power);
    }
    void aiTick(){
        if(!autoOpponent||elapsed%hz)return;
        constexpr int owner=1;
        const auto home=homeCell(mission,owner);
        auto around=[&](int dx,int dy){return Cell{home.x+dx,home.y+dy};};
        const bool veteran=difficulty==Difficulty::Veteran,relaxed=difficulty==Difficulty::Relaxed;
        Id crew=0;unsigned workers=0;
        for(auto& u:units)if(u.owner==owner&&u.hp>0&&u.kind==UnitKind::Crew){
            ++workers;
            if(!crew&&(u.order==Order::Idle||u.order==Order::Gather))crew=u.id;
            else if(veteran&&u.order==Order::Idle&&u.cargo==0&&crew&&unit(crew)->order!=Order::Idle)crew=u.id;
        }
        if(crew){
            for(auto& b:buildings)if(b.owner==owner&&!b.complete()&&
                std::none_of(units.begin(),units.end(),[&](const auto& u){return u.owner==owner&&u.hp>0&&u.order==Order::Build&&u.target==b.id;})){
                if(workAt(crew,b.id)==Result::Ok){crew=0;break;}
            }
        }
        // Experienced AI repairs priority structures using actual crew work
        // and paid timber; it never receives injected stock or free units.
        if(veteran&&crew&&teams[owner].stock[0]>0){
            for(auto& b:buildings)if(b.owner==owner&&b.complete()&&
                (b.kind==BuildingKind::Core||b.kind==BuildingKind::Tower)&&b.hp*3<spec(b.kind).hp*2&&
                !assignedTo(b.id,Order::Repair)){
                if(workAt(crew,b.id)==Result::Ok){crew=0;break;}
            }
        }
        if(crew){
            if(population(owner)+queued(owner)+1>=capacity(owner)&&!std::any_of(buildings.begin(),buildings.end(),[](auto& b){return b.owner==1&&b.kind==BuildingKind::Habitat&&b.hp>0&&!b.complete();}))
                aiBuild(crew,BuildingKind::Habitat);
            else if(!hasBuilding(owner,BuildingKind::Yard))aiBuild(crew,BuildingKind::Yard);
            else if(veteran){
                const auto& team=teams[owner];
                if(workers>=4&&!hasBuilding(owner,BuildingKind::Depot))
                    aiBuild(crew,BuildingKind::Depot,around(-3,-3));
                else if(team.tier>=2&&!hasBuilding(owner,BuildingKind::MachineShop))
                    aiBuild(crew,BuildingKind::MachineShop);
                else if(team.tier>=2&&!hasBuilding(owner,BuildingKind::Tower))
                    aiBuild(crew,BuildingKind::Tower,around(-4,0));
                else if(mission==Mission::TwinCrossings&&elapsed>=90u*hz&&team.tier>=2&&!hasBuilding(owner,BuildingKind::Clinic))
                    aiBuild(crew,BuildingKind::Clinic,around(-2,2));
                else if(mission==Mission::TwinCrossings&&elapsed>=110u*hz&&team.tier>=2&&!hasBuilding(owner,BuildingKind::Exchange))
                    aiBuild(crew,BuildingKind::Exchange);
            }
        }
        if(veteran&&mission==Mission::TwinCrossings&&elapsed>=110u*hz){
            // Convert only genuine excess timber when provisions are low.
            if(teams[owner].stock[0]>=110&&teams[owner].stock[3]<24)trade(owner,0,3,30);
            if(teams[owner].stock[3]>0&&hasClinic(owner)){
                std::vector<Id> wounded;
                for(const auto& u:units)if(u.owner==owner&&u.hp>0&&u.kind!=UnitKind::Crew&&
                    u.order!=Order::Move&&u.hp*2<spec(u.kind).hp&&
                    (u.order!=Order::Idle||!clinicNear(owner,u.x,u.y)))wounded.push_back(u.id);
                evacuate(owner,wounded);
            }
        }
        if(veteran)veteranResearch();
        // Keep exits clear by sending newly trained troops to a staging tile.
        for(auto& b:buildings)if(b.owner==owner&&b.complete()&&b.kind==BuildingKind::Yard&&!b.hasRally){
            for(auto p:std::array<Cell,3>{{around(-3,-1),around(-3,1),around(-1,2)}})if(setRally(owner,b.id,p)==Result::Ok)break;
        }
        // Reserve provisions for tier research instead of spending every
        // delivery immediately on the production queue. Keep the first four
        // workers available even while saving up for an upgrade.
        const auto& team=teams[owner];
        const int reserve=veteran&&team.research==Research::None?
            (team.tier==1&&elapsed>=20u*hz?45:team.tier==2&&elapsed>=100u*hz?90:0):0;
        if(workers<crewLimit(difficulty)&&(workers<4||team.stock[3]>=reserve+spec(UnitKind::Crew).cost[3]))
            queueUnit(owner,UnitKind::Crew);
        if(hasBuilding(owner,BuildingKind::Yard)&&(!relaxed||elapsed%(5*hz)==0)&&
            (!reserve||team.stock[3]>=reserve+30)){
            if(veteran&&teams[owner].tier>=2&&hasBuilding(owner,BuildingKind::MachineShop)&&elapsed%(4*hz)==0){
                if(queueUnit(owner,teams[owner].tier==3?UnitKind::Ram:UnitKind::Rover)!=Result::Ok)
                    queueUnit(owner,UnitKind::Guard);
            }else if((veteran||mission==Mission::HoldRelay)&&elapsed%(3*hz)==0)queueUnit(owner,UnitKind::Ranger);
            else queueUnit(owner,UnitKind::Guard);
        }
        unsigned crewOrdinal=0;
        constexpr unsigned priorities[]{0,3,2,1};
        for(auto& u:units)if(u.owner==owner&&u.hp>0&&u.kind==UnitKind::Crew){
            const int preferred=reserve&&crewOrdinal%2==0?3:priorities[crewOrdinal%4];
            ++crewOrdinal;
            if(u.order!=Order::Idle)continue;
            if(u.cargo>0&&deliver(u.id)==Result::Ok)continue;
            int n=-1;float best=std::numeric_limits<float>::max();
            for(bool crowd:{true,false}){
                for(std::size_t i=0;i<nodes.size();++i)if(harvestable(owner,int(i))){
                    const auto& v=nodes[i];float d=distance(u.x,u.y,v.cell.x,v.cell.y)+(v.kind==unsigned(preferred)?0.f:9.f);
                    if(d<best&&!path(u,v.cell,true,crowd).empty()){best=d;n=int(i);}
                }
                if(n>=0)break;
            }
            if(n>=0)gather(u.id,n);
        }
        const auto raidStart=raidSeconds(mission,difficulty);
        Id threat=0;
        if(veteran){
            if(const auto* home=building(core(owner))){
                float best=6.f;
                for(const auto& e:units)if(e.owner==0&&e.hp>0&&e.kind!=UnitKind::Crew){
                    const float d=distance(e.x,e.y,home->cell.x,home->cell.y);
                    if(d<best){threat=e.id;best=d;}
                }
            }
        }
        unsigned attackers=0;
        for(const auto& u:units)if(u.owner==owner&&u.hp>0&&u.kind!=UnitKind::Crew&&u.order==Order::Attack)++attackers;
        // Send one actual combat unit to contest an occupied objective.
        // The remaining force continues its ordinary economy/raid strategy.
        Id challenger=0;Cell contest{};
        if(mission==Mission::SignalNetwork&&!relaxed&&!threat&&elapsed>=15u*hz){
            float best=std::numeric_limits<float>::max();
            for(unsigned i=0;i<signalCells.size();++i){
                const auto state=signalState(i);
                if(state!=SignalState::Friendly&&state!=SignalState::Contested)continue;
                const auto c=signalCells[i];
                for(const auto& u:units)if(u.hp>0&&u.owner==owner&&u.kind!=UnitKind::Crew){
                    const auto d=distance(u.x,u.y,c.x,c.y);
                    if(d<best){best=d;challenger=u.id;contest=c;}
                }
            }
            if(auto* u=unit(challenger)){
                const auto d=distance(u->x,u->y,contest.x,contest.y);
                if(d<=signalRadius){if(u->order!=Order::Idle)idle(*u);}
                else if(u->order!=Order::AttackMove||!same(u->goal,contest))move(u->id,contest,true);
            }
        }
        if(elapsed>=std::uint64_t(raidStart)*hz||threat){
            const Id target=core(0);
            if(target)for(auto& u:units)if(u.owner==owner&&u.hp>0&&u.kind!=UnitKind::Crew&&u.id!=challenger){
                if(relaxed){
                    // A gentle opening and at most two committed raiders.
                    if(attackers<2&&u.order==Order::Idle&&attack(u.id,target)==Result::Ok)++attackers;
                    continue;
                }
                if(veteran&&mission==Mission::TwinCrossings&&elapsed>=110u*hz&&
                    team.stock[3]>0&&u.hp<spec(u.kind).hp&&
                    (clinicNear(owner,u.x,u.y)||(u.order==Order::Move&&clinicNear(owner,float(u.goal.x),float(u.goal.y)))))continue;
                Id objective=threat?threat:target;
                if(mission==Mission::HoldRelay||veteran){
                    float best=5.5f;
                    if(!threat){
                        for(auto& b:buildings)if(b.owner==0&&b.hp>0&&b.kind==BuildingKind::Tower){
                            float d=distance(u.x,u.y,b.cell.x,b.cell.y);if(d<best){best=d;objective=b.id;}
                        }
                        for(auto& e:units)if(e.owner==0&&e.hp>0&&e.kind!=UnitKind::Crew){
                            float d=distance(u.x,u.y,e.x,e.y);if(d<best){best=d;objective=e.id;}
                        }
                    }
                    if(u.order!=Order::Attack||u.target!=objective)attack(u.id,objective);
                }else if(u.order==Order::Idle)attack(u.id,objective);
            }
        }
    }
    void tick(){
        events=0;
        if(result)return;
        ++elapsed;pruneStrikes();
        for(auto& t:teams)researchTick(t);
        // Production may append units, but this loop does not hold unit refs.
        for(auto& b:buildings)buildingTick(b);
        for(auto& u:units)unitTick(u);
        updateSignals();
        result=outcome();
        if(!result)aiTick();
        // IDs never change; dead entities can be reclaimed safely.
        units.erase(std::remove_if(units.begin(),units.end(),[](auto& u){return u.hp<=0;}),units.end());
        buildings.erase(std::remove_if(buildings.begin(),buildings.end(),[](auto& b){return b.hp<=0;}),buildings.end());
    }
};
} // namespace aoe::rts
