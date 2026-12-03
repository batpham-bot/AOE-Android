#include <SDL.h>
#include <array>
#include "genie_resources.h"
#include "pathfinding.h"
#include "classic_scenario.h"
#include "prototype_ui.h"
#include "terrain_tile.h"
#include "resource_inventory.h"
#include "classic_catalog.h"
#include <future>
#include <chrono>
#include <jni.h>
#include <zlib.h>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <string>
#include <vector>
#include <cctype>
#include <cmath>

#include <algorithm>
#include <cstdint>

namespace {
namespace ui = aoe::prototype_ui;
ui::Page commandPage=ui::Page::Economy;
std::mutex g_importMutex;
std::string g_pendingImportPath;
bool g_importPending = false;
struct SpriteFrame { SDL_Texture* texture; int w,h,hx,hy; };
std::array<std::vector<SpriteFrame>,21> spriteSets;
std::array<unsigned,21> spriteAngles{}, spriteStride{};
std::array<unsigned,21> spriteFrameMs{};
void clearSprites(){for(auto& set:spriteSets){for(auto& f:set)SDL_DestroyTexture(f.texture);set.clear();}}
SDL_Texture* g_importedSprite = nullptr;
std::array<std::vector<SDL_Texture*>,4> g_terrain{};
int g_spriteWidth = 0, g_spriteHeight = 0;
int g_spriteHotspotX = 0, g_spriteHotspotY = 0;

constexpr int kWidth = 960;
constexpr int kHeight = 540;
constexpr int kTile = 30;
constexpr int kMapX = 30;
constexpr int kMapY = 90;
int kColumns = 30;
int kRows = 13;
int cameraX=0,cameraY=0;
float zoom=1.f;
void changeZoom(float factor){zoom=std::clamp(zoom*factor,0.75f,1.75f);}
void clampCamera(){cameraX=std::clamp(cameraX,std::min(-440,-(kColumns-9)*20),std::max(300,(kRows+7)*20));cameraY=std::clamp(cameraY,std::min(-320,200-(kColumns+kRows-2)*10),200);}
void panCamera(int dx,int dy){cameraX+=dx;cameraY+=dy;clampCamera();}

bool structureBlocked(int x,int y);
struct Unit {
    float x=5, y=5;
    bool soldier=false, archer=false, cavalry=false, siege=false;
    float cooldown=0;
    float range() const {return siege?6.f:(archer?4.f:1.3f);}
    int damage() const {return siege?15:(cavalry?8:(archer?3:5));}
    int enemyId=0, attackTarget=0; // -1 town, positive stable enemy ID
    float chaseTimer=0;
    int facing=0;
    float attackTime=0;
    void face(float tx,float ty){if(std::abs(tx-x)+std::abs(ty-y)>0.001f) facing=(int(std::lround(std::atan2(ty-y,tx-x)*4/3.14159265f))+8)%8;}
    int hp=25;
    std::vector<aoe::Cell> route;
    std::size_t next=0;
    bool selected=false;
    void command(int tx,int ty) {
        std::vector<std::uint8_t> blocked(kColumns*kRows);
        for(int y=0;y<kRows;++y) for(int x=0;x<kColumns;++x)
            blocked[y*kColumns+x]=(x>21&&y<5)||(x>24&&y<9)||structureBlocked(x,y);
        int sx=int(std::lround(x)),sy=int(std::lround(y));
        if(sx>=0&&sx<kColumns&&sy>=0&&sy<kRows)blocked[sy*kColumns+sx]=0;
        // Allow explicit interaction destinations; intermediate structures remain blocked.
        if(tx>=0&&tx<kColumns&&ty>=0&&ty<kRows&&structureBlocked(tx,ty))blocked[ty*kColumns+tx]=0;
        route=aoe::findPath(kColumns,kRows,blocked,{int(std::lround(x)),int(std::lround(y))},{tx,ty});
        next=0;
    }
    void tick(float dt) {
        attackTime=std::max(0.f,attackTime-dt);
        if(next>=route.size()) return;
        float dx=route[next].x-x,dy=route[next].y-y;
        if(std::abs(dx)+std::abs(dy)>0.001f) facing=(int(std::lround(std::atan2(dy,dx)*4/3.14159265f))+8)%8;
        float d=std::sqrt(dx*dx+dy*dy), step=(siege?1.4f:(cavalry?4.f:2.5f))*dt;
        if(d<=step){x=route[next].x;y=route[next].y;++next;}
        else {x+=dx*step/d;y+=dy*step/d;}
    }
};
std::vector<Unit> units(3);
struct InitialUnits { InitialUnits(){units[1].x=6;units[2].y=6;} } initialUnits;
int activeUnit=-1;
bool groupSelect=false, boxSelect=false;
struct ResourceNode { int x,y,kind,remaining; bool farm=false; };
std::vector<ResourceNode> nodes{{8,5,0,200},{9,7,1,200},{12,6,2,200},{10,10,3,200}};
bool placingFarm=false;
std::array<int,4> stock{{100,0,0,100}};
std::vector<int> gatherTarget(3,-1);
std::vector<float> gatherTime(3,0);
std::vector<int> cargo(3,0);
std::vector<int> cargoKind(3,-1);
std::vector<bool> returning(3,false);
constexpr int townX=3,townY=5;
int townHP=300;
int townRepairer=-1;
float townRepairClock=0;
int populationLimit=4;
float training=0;
bool trainingSoldier=false, trainingArcher=false, trainingCavalry=false, trainingSiege=false;
bool archeryRange=false, stable=false, workshop=false;
bool barracks=false;
constexpr int enemyTownX=20,enemyTownY=10;
int enemyTownHP=200;
std::vector<Unit> enemies;
int nextEnemyId=1;
int enemyFood=100,enemyWood=100,enemyWorkers=3,enemyHouses=0;
bool enemyBarracks=false;
float enemyEconomyClock=0;
int livingPopulation(){return int(std::count_if(units.begin(),units.end(),[](const Unit& u){return u.hp>0;}));}
struct HouseSite { int x,y; float progress; int hp=100; float repairClock=0; };
std::vector<HouseSite> houses;

void enemyEconomy(float dt) {
    enemyEconomyClock+=dt;
    if(enemyEconomyClock<5) return;
    enemyEconomyClock-=5;
    enemyFood+=enemyWorkers*5; enemyWood+=enemyWorkers*4;
    int soldiers=int(std::count_if(enemies.begin(),enemies.end(),[](const Unit& u){return u.hp>0;}));
    int cap=4+enemyHouses*4;
    if(enemyWorkers+soldiers>=cap && enemyWood>=30 && enemyHouses<5){enemyWood-=30;++enemyHouses;cap+=4;}
    if(enemyWorkers<6 && enemyFood>=50 && enemyWorkers+soldiers<cap){enemyFood-=50;++enemyWorkers;}
    if(!enemyBarracks && enemyWood>=75){enemyWood-=75;enemyBarracks=true;}
    if(enemyBarracks && enemyFood>=50 && enemyWorkers+soldiers<cap){
        enemyFood-=50;Unit u;u.x=enemyTownX;u.y=enemyTownY;u.hp=40;u.soldier=true;u.enemyId=nextEnemyId++;enemies.push_back(u);
    }
    for(auto& e:enemies) if(e.hp>0) {
        const Unit* target=nullptr;float best=1000;
        for(const auto& u:units) if(u.hp>0){float d=std::hypot(u.x-e.x,u.y-e.y);if(d<best){best=d;target=&u;}}
        const HouseSite* house=nullptr;for(const auto& h:houses)if(h.hp>0){float d=std::hypot(h.x-e.x,h.y-e.y);if(d<best){best=d;house=&h;}}
        float td=std::hypot(e.x-townX,e.y-townY);
        if(townHP>0&&td<best){if(td>1.2f)e.command(townX,townY);else{e.route.clear();e.next=0;}}
        else if(house){if(best>1.2f)e.command(house->x,house->y);else{e.route.clear();e.next=0;}}
        else if(target && best>1.2f)e.command(int(std::lround(target->x)),int(std::lround(target->y)));
    }
}
void chaseTargets(float dt){
    for(auto& u:units)if(u.hp>0&&u.soldier&&u.attackTarget){
        float tx=enemyTownX,ty=enemyTownY;
        if(u.attackTarget>0){
            auto it=std::find_if(enemies.begin(),enemies.end(),[&](const Unit& e){return e.hp>0&&e.enemyId==u.attackTarget;});
            if(it==enemies.end()){u.attackTarget=0;continue;}
            tx=it->x;ty=it->y;
        }else if(enemyTownHP<=0){u.attackTarget=0;continue;}
        if(std::hypot(u.x-tx,u.y-ty)<=u.range()-0.1f){u.route.clear();u.next=0;u.face(tx,ty);continue;}
        u.chaseTimer-=dt;
        if(u.chaseTimer<=0){u.command(int(std::lround(tx)),int(std::lround(ty)));u.chaseTimer=0.5f;}
    }
}
int matchResult=0;
int age=1;
float ageTimer=0;
std::array<int,3> techLevel{};
int researchKind=-1;
float researchTimer=0;
void startResearch(int kind){
    if(researchKind>=0||age<2||techLevel[kind]>=age-1)return;
    int level=techLevel[kind]+1,food=60*level,gold=kind==2?0:40*level,wood=kind==2?50*level:0;
    if(stock[3]<food||stock[1]<gold||stock[0]<wood)return;
    stock[3]-=food;stock[1]-=gold;stock[0]-=wood;researchKind=kind;researchTimer=20.f+5.f*level;
}
void tickResearch(float dt){if(researchKind<0)return;researchTimer-=dt;if(researchTimer<=0){++techLevel[researchKind];researchKind=-1;researchTimer=0;}}
float combatClock=0;

struct Depot {int x,y;bool food;};
std::vector<Depot> depots;
int placingDepot=0;
struct Defense {int x,y;bool tower;int hp;};
std::vector<Defense> defenses;
int placingDefense=0;
bool structureBlocked(int x,int y){
    if((x==townX&&y==townY)||(enemyTownHP>0&&x==enemyTownX&&y==enemyTownY)||(barracks&&x==2&&y==7))return true;
    for(const auto& h:houses)if(h.hp>0&&h.x==x&&h.y==y&&h.progress>=1.f)return true;
    for(const auto& d:depots)if(d.x==x&&d.y==y)return true;
    for(const auto& d:defenses)if(d.hp>0&&d.x==x&&d.y==y)return true;
    if(archeryRange&&x==3&&y==8)return true;
    if(stable&&x==5&&y==8)return true;
    if(workshop&&x==7&&y==8)return true;
    return false;
}
void separateIdleUnits(float dt){
    // Soft separation only for idle soldiers; workers need exact interaction coordinates.
    for(std::size_t i=0;i<units.size();++i)for(std::size_t j=i+1;j<units.size();++j){
        auto& a=units[i];auto& b=units[j];
        if(a.hp<=0||b.hp<=0||!a.soldier||!b.soldier||a.attackTarget||b.attackTarget||a.next<a.route.size()||b.next<b.route.size())continue;
        float dx=b.x-a.x,dy=b.y-a.y,d=std::hypot(dx,dy);
        if(d>=0.65f)continue;
        if(d<0.001f){dx=1;dy=0;d=1;}else{dx/=d;dy/=d;}
        float step=std::min(0.65f,dt*0.7f);
        auto shift=[&](Unit& u,float sign){float x=u.x+sign*dx*step,y=u.y+sign*dy*step;int tx=int(std::lround(x)),ty=int(std::lround(y));
            if(x>=0&&y>=0&&x<=kColumns-1&&y<=kRows-1&&!structureBlocked(tx,ty)&&!((tx>21&&ty<5)||(tx>24&&ty<9))){u.x=x;u.y=y;}};
        shift(a,-1);shift(b,1);
    }
}
int builder=-1, buildingSite=-1;
bool placingHouse=false;
void trainVillager() {
    if(training>0 || livingPopulation()>=populationLimit || stock[3]<50) return;
    stock[3]-=50; training=15; trainingSoldier=false;trainingArcher=false;trainingCavalry=false;trainingSiege=false;
}
void tickTraining(float dt) {
    if(training<=0) return;
    training-=dt;
    if(training>0) return;
    Unit u; u.x=townX+1; u.y=townY;
    u.soldier=trainingSoldier;u.archer=trainingArcher;u.cavalry=trainingCavalry;u.siege=trainingSiege; u.hp=u.siege?55:(u.cavalry?80:(u.archer?30:(u.soldier?40:25)));
    if(u.siege){u.x=8;u.y=8;}else if(u.cavalry){u.x=6;u.y=8;}else if(u.archer){u.x=4;u.y=8;}else if(u.soldier){u.x=3;u.y=7;}
    units.push_back(u); gatherTarget.push_back(-1); gatherTime.push_back(0);
    cargo.push_back(0); cargoKind.push_back(-1); returning.push_back(false);
    training=0;
}
bool placeHouse(int x,int y) {
    if(builder>=0 || stock[0]<30 || std::count_if(houses.begin(),houses.end(),[](const HouseSite& h){return h.hp>0;})>=20 || (x==townX&&y==townY) ||
        (x>21&&y<5)||(x>24&&y<9)) return false;
    for(auto h:houses) if(h.hp>0&&h.x==x&&h.y==y) return false;
    for(auto n:nodes) if(n.x==x&&n.y==y&&n.remaining>0) return false;
    for(auto& u:units) if(std::abs(u.x-x)<1 && std::abs(u.y-y)<1) return false;
    if(activeUnit<0 || units[activeUnit].hp<=0 || units[activeUnit].soldier)return false;
    auto& u=units[activeUnit];
    u.command(x,y);
    if(u.route.empty())return false;
    stock[0]-=30; houses.push_back({x,y,0});
    builder=activeUnit; buildingSite=int(houses.size())-1;
    gatherTarget[builder]=-1; returning[builder]=false; gatherTime[builder]=0;
    return true;
}
void constructionTick(float dt) {
    if(townRepairer>=0){auto& v=units[townRepairer];if(v.hp<=0||townHP>=300||townHP<=0||stock[0]<=0){townRepairer=-1;townRepairClock=0;}else if(v.next>=v.route.size()&&std::hypot(v.x-townX,v.y-townY)<0.1f){townRepairClock+=dt;if(townRepairClock>=1.f){townRepairClock-=1.f;--stock[0];townHP=std::min(300,townHP+10);}}}
    if(builder<0 || buildingSite<0)return;
    auto& u=units[builder]; auto& h=houses[buildingSite];
    if(u.hp<=0||h.hp<=0){builder=-1;buildingSite=-1;return;}
    if(u.next<u.route.size() || std::hypot(u.x-h.x,u.y-h.y)>0.1f)return;
    if(h.progress>=1.f){
        if(h.hp>=100||stock[0]<=0){builder=-1;buildingSite=-1;return;}
        h.repairClock+=dt;if(h.repairClock>=1.f){h.repairClock-=1.f;--stock[0];h.hp=std::min(100,h.hp+10);}return;
    }
    h.progress=std::min(1.f,h.progress+dt/12.f);
    if(h.progress>=1.f){populationLimit+=4;builder=-1;buildingSite=-1;}
}
bool placeFarm(int x,int y){
    if(age<2||stock[0]<60||activeUnit<0||groupSelect||units[activeUnit].hp<=0||units[activeUnit].soldier)return false;
    if(x<0||y<0||x>=kColumns||y>=kRows||structureBlocked(x,y)||((x>21&&y<5)||(x>24&&y<9)))return false;
    for(const auto& h:houses)if(h.hp>0&&h.x==x&&h.y==y)return false;
    int existing=-1;
    for(std::size_t i=0;i<nodes.size();++i)if(nodes[i].x==x&&nodes[i].y==y){
        if(!nodes[i].farm||nodes[i].remaining>0)return false;
        existing=int(i);
    }
    auto& u=units[activeUnit];auto oldRoute=u.route;auto oldNext=u.next;
    u.command(x,y);
    if(u.route.empty()){u.route=std::move(oldRoute);u.next=oldNext;return false;}
    stock[0]-=60;
    if(existing<0){existing=int(nodes.size());nodes.push_back({x,y,3,250,true});}
    else nodes[existing].remaining=250;
    if(activeUnit==builder){builder=-1;buildingSite=-1;}
    gatherTarget[activeUnit]=existing;gatherTime[activeUnit]=0;returning[activeUnit]=false;
    return true;
}
bool placeDepot(int x,int y){
    if(stock[0]<120||activeUnit<0||groupSelect||units[activeUnit].hp<=0||units[activeUnit].soldier)return false;
    if(x<0||y<0||x>=kColumns||y>=kRows||structureBlocked(x,y)||((x>21&&y<5)||(x>24&&y<9)))return false;
    for(const auto& h:houses)if(h.hp>0&&h.x==x&&h.y==y)return false;
    for(const auto& n:nodes)if(n.x==x&&n.y==y)return false;
    for(const auto& u:units)if(u.hp>0&&std::hypot(u.x-x,u.y-y)<0.8f)return false;
    Unit probe=units[activeUnit];probe.command(x,y);if(probe.route.empty())return false;
    stock[0]-=120;depots.push_back({x,y,placingDepot==2});return true;
}
bool acceptsDeposit(int x,int y,int kind){
    if(x==townX&&y==townY)return true;
    for(const auto& d:depots)if(d.x==x&&d.y==y&&d.food==(kind==3))return true;
    return false;
}
void routeDeposit(Unit& u,int kind){
    Unit probe=u;probe.command(townX,townY);
    auto best=probe.route;
    for(const auto& d:depots)if(d.food==(kind==3)){
        probe.command(d.x,d.y);
        if(!probe.route.empty()&&(best.empty()||probe.route.size()<best.size()))best=probe.route;
    }
    u.route=std::move(best);u.next=0;
}
bool placeDefense(int x,int y){
    if(age<2||activeUnit<0||groupSelect||units[activeUnit].hp<=0||units[activeUnit].soldier)return false;
    bool tower=placingDefense==1;int cost=tower?150:5;
    if(stock[2]<cost||x<0||y<0||x>=kColumns||y>=kRows||structureBlocked(x,y)||((x>21&&y<5)||(x>24&&y<9)))return false;
    for(const auto& h:houses)if(h.hp>0&&h.x==x&&h.y==y)return false;
    for(const auto& n:nodes)if(n.x==x&&n.y==y)return false;
    for(const auto& u:units)if(u.hp>0&&std::hypot(u.x-x,u.y-y)<0.8f)return false;
    for(const auto& e:enemies)if(e.hp>0&&std::hypot(e.x-x,e.y-y)<0.8f)return false;
    Unit probe=units[activeUnit];probe.command(x,y);if(probe.route.empty())return false;
    stock[2]-=cost;defenses.push_back({x,y,tower,tower?150:100});return true;
}
bool commandBar(int x,int y) {
    if(matchResult)return true;
    if(y>=65&&y<81&&x>=600&&x<840){int mode=x<720?1:2;placingDefense=placingDefense==mode?0:mode;placingDepot=0;placingHouse=placingFarm=boxSelect=false;return true;}
    if((y>=42&&y<64)||y>=500)placingDefense=0;
    if(matchResult)return true;
    if(y>=65&&y<81&&x>=22&&x<382){startResearch((x-22)/120);return true;}
    if(y>=42&&y<64&&x>=730&&x<938){
        if(x<834){
            if(age>=3&&!workshop&&stock[0]>=200&&!structureBlocked(7,8)){
                bool free=true;
                for(const auto& n:nodes)if(n.x==7&&n.y==8)free=false;
                for(const auto& h:houses)if(h.x==7&&h.y==8)free=false;
                for(const auto& u:units)if(u.hp>0&&std::hypot(u.x-7,u.y-8)<0.8f)free=false;
                if(free){stock[0]-=200;workshop=true;}
            }
        }else if(workshop&&training<=0&&stock[0]>=180&&stock[1]>=80&&livingPopulation()<populationLimit){
            stock[0]-=180;stock[1]-=80;training=40;trainingSoldier=trainingSiege=true;trainingArcher=trainingCavalry=false;
        }
        return true;
    }
    if(y>=42&&y<64&&x>=480&&x<720){
        if(x<590){
            if(age>=2&&barracks&&!stable&&stock[0]>=150&&!structureBlocked(5,8)){
                bool free=true;
                for(const auto& n:nodes)if(n.x==5&&n.y==8)free=false;
                for(const auto& h:houses)if(h.x==5&&h.y==8)free=false;
                for(const auto& u:units)if(u.hp>0&&std::hypot(u.x-5,u.y-8)<0.8f)free=false;
                if(free){stock[0]-=150;stable=true;}
            }
        }else if(age>=3&&stable&&training<=0&&stock[3]>=70&&stock[1]>=80&&livingPopulation()<populationLimit){
            stock[3]-=70;stock[1]-=80;training=30;trainingSoldier=trainingCavalry=true;trainingArcher=false;trainingSiege=false;
        }
        return true;
    }
    if(y>=42&&y<64&&x>=250&&x<470){
        if(x<360){if(age>=2&&barracks&&!archeryRange&&stock[0]>=150&&!structureBlocked(3,8)){
            bool free=true;for(const auto& n:nodes)if(n.x==3&&n.y==8)free=false;for(const auto& h:houses)if(h.x==3&&h.y==8)free=false;
            if(free){stock[0]-=150;archeryRange=true;}
        }}else if(archeryRange&&training<=0&&stock[0]>=40&&stock[3]>=20&&livingPopulation()<populationLimit){stock[0]-=40;stock[3]-=20;training=25;trainingSoldier=trainingArcher=true;trainingCavalry=false;trainingSiege=false;}
        return true;
    }
    if(y>=42&&y<64&&x>=22&&x<242){
        int mode=x<132?1:2;placingDepot=placingDepot==mode?0:mode;
        placingHouse=placingFarm=boxSelect=false;return true;
    }
    if(y<500 || y>=540) return false;
    if(matchResult) return true;
    placingDepot=0;
    if(x>=470&&x<620 && age<4 && ageTimer<=0 && stock[3]>=200*age) {stock[3]-=200*age; ageTimer=30;}
    if(x>=22&&x<172){
        groupSelect=!groupSelect;activeUnit=-1;
        for(std::size_t i=0;i<units.size();++i){units[i].selected=groupSelect && units[i].hp>0 && units[i].soldier;if(units[i].selected && activeUnit<0)activeUnit=int(i);}
    }
    if(x>=630&&x<750){boxSelect=!boxSelect;placingHouse=false;placingFarm=false;}
    if(x>=190&&x<262) trainVillager();
    if(x>=272&&x<344){placingHouse=!placingHouse;placingFarm=false;}
    if(x>=430&&x<468){placingFarm=!placingFarm;placingHouse=false;boxSelect=false;}
    if(x>=354&&x<426 && !barracks && stock[0]>=75) {stock[0]-=75; barracks=true;}
    if(x>=760&&x<938 && barracks && training<=0 && stock[3]>=50 &&
       livingPopulation()<populationLimit) {
        stock[3]-=50; training=20; trainingSoldier=true;trainingArcher=false;trainingCavalry=false;trainingSiege=false;
    }
    return true;
}
void gatherTick(float dt) {
    for(std::size_t i=0;i<units.size();++i) {
        auto& u=units[i];
        if(u.hp<=0) continue;
        int n=gatherTarget[i];
        if(returning[i]) {
            if(u.next<u.route.size())continue;
            if(!acceptsDeposit(int(std::lround(u.x)),int(std::lround(u.y)),cargoKind[i])){routeDeposit(u,cargoKind[i]);continue;}
            if(cargoKind[i]>=0) stock[cargoKind[i]]+=cargo[i];
            cargo[i]=0; cargoKind[i]=-1; returning[i]=false;
            if(n>=0 && nodes[n].remaining>0) u.command(nodes[n].x,nodes[n].y);
            else gatherTarget[i]=-1;
            continue;
        }
        if(n<0 || u.soldier) continue;
        auto& node=nodes[n];
        if(u.next<u.route.size() || std::abs(u.x-node.x)+std::abs(u.y-node.y)>0.1f) continue;
        if(cargo[i]>0 && cargoKind[i]!=node.kind) {
            returning[i]=true; routeDeposit(u,cargoKind[i]); continue;
        }
        gatherTime[i]+=dt*(1.f+0.15f*techLevel[2]);
        if(gatherTime[i]>=1.0f && node.remaining>0) {
            gatherTime[i]-=1.0f; --node.remaining; ++cargo[i]; cargoKind[i]=node.kind;
        }
        if(cargo[i]>=10 || node.remaining<=0) {
            if(cargo[i]>0) { returning[i]=true; routeDeposit(u,cargoKind[i]); }
            else gatherTarget[i]=-1;
        }
    }
}
bool seenAt(float x,float y,bool current);
void commandTile(int x,int y) {
    if(matchResult) return;
    if(placingDefense){if(placeDefense(x,y)&&placingDefense==1)placingDefense=0;return;}
    if(placingDepot){if(placeDepot(x,y))placingDepot=0;return;}
    if(placingFarm){if(placeFarm(x,y))placingFarm=false;return;}
    if(placingHouse) { if(placeHouse(x,y)) placingHouse=false; return; }
    for(std::size_t i=0;i<units.size();++i) {
        if(units[i].hp<=0) continue;
        if(std::abs(units[i].x-x)<0.7f && std::abs(units[i].y-y)<0.7f) {
            groupSelect=false;
            for(auto& u:units) u.selected=false;
            activeUnit=static_cast<int>(i); units[i].selected=true; return;
        }
    }
    int target=0;
    for(const auto& e:enemies)if(e.hp>0&&seenAt(e.x,e.y,true)&&std::hypot(e.x-x,e.y-y)<0.8f){target=e.enemyId;break;}
    if(!target&&enemyTownHP>0&&x==enemyTownX&&y==enemyTownY&&seenAt(x,y,true))target=-1;
    if(target){
        bool issued=false;
        for(auto& u:units)if(u.selected&&u.hp>0&&u.soldier){u.attackTarget=target;u.chaseTimer=0;u.route.clear();u.next=0;issued=true;}
        if(issued)return;
    }
    if(groupSelect){
        int slot=0;
        for(std::size_t i=0;i<units.size();++i){auto& u=units[i];if(!u.selected||u.hp<=0)continue;
            if(int(i)==builder){builder=-1;buildingSite=-1;}
            u.attackTarget=0;
            gatherTarget[i]=-1;returning[i]=false;gatherTime[i]=0;
            int tx=std::clamp(x+slot%3-1,0,kColumns-1),ty=std::clamp(y+slot/3,0,kRows-1);
            u.command(tx,ty);if(u.route.empty())u.command(x,y);++slot;
        }
        return;
    }
    if(activeUnit>=0) {
        units[activeUnit].attackTarget=0;
        if(activeUnit==townRepairer){townRepairer=-1;townRepairClock=0;}
        if(activeUnit==builder){builder=-1;buildingSite=-1;}
        if(!units[activeUnit].soldier)for(std::size_t j=0;j<houses.size();++j){
            auto& h=houses[j];if(h.hp>0&&h.x==x&&h.y==y&&(h.progress<1.f||h.hp<100)){
                units[activeUnit].command(x,y);if(!units[activeUnit].route.empty()){builder=activeUnit;buildingSite=int(j);gatherTarget[builder]=-1;returning[builder]=false;return;}
            }
        }
        returning[activeUnit]=false;
        gatherTarget[activeUnit]=-1;
        gatherTime[activeUnit]=0;
        for(std::size_t n=0;n<nodes.size();++n) {
            if(nodes[n].x==x && nodes[n].y==y && nodes[n].remaining>0) {
                gatherTarget[activeUnit]=static_cast<int>(n);
                break;
            }
        }
        if(x==townX&&y==townY&&townHP<300&&!units[activeUnit].soldier&&cargo[activeUnit]==0){townRepairer=activeUnit;townRepairClock=0;units[activeUnit].command(x,y);return;}
        if(acceptsDeposit(x,y,cargoKind[activeUnit])) returning[activeUnit]=true;
        units[activeUnit].command(x,y);
    }
}

struct Color {
    Uint8 r, g, b, a;
};

Color tileColor(int x, int y) {
    // Deterministic terrain pattern used only to validate SDL rendering/input.
    const std::uint32_t hash = static_cast<std::uint32_t>(
        (x * 73856093u) ^ (y * 19349663u) ^ ((x + y) * 83492791u));
    const int n = static_cast<int>(hash % 100u);
    if ((x > 21 && y < 5) || (x > 24 && y < 9)) return {48, 102, 139, 255};
    if (n < 10) return {76, 91, 48, 255};
    if (n < 19) return {116, 94, 57, 255};
    if (n < 25) return {54, 83, 46, 255};
    return {89, 119, 61, 255};
}

void fill(SDL_Renderer* renderer, int x, int y, int w, int h, Color c) {
    SDL_SetRenderDrawColor(renderer, c.r, c.g, c.b, c.a);
    SDL_Rect rect{x, y, w, h};
    SDL_RenderFillRect(renderer, &rect);
}


bool readBinaryFile(const std::filesystem::path& path, std::vector<std::uint8_t>& bytes) {
    std::ifstream file(path, std::ios::binary);
    if (!file) return false;
    file.seekg(0, std::ios::end);
    const std::streamoff length = file.tellg();
    if (length <= 0 || length > 512LL * 1024LL * 1024LL) return false;
    file.seekg(0, std::ios::beg);
    bytes.resize(static_cast<std::size_t>(length));
    return static_cast<bool>(file.read(reinterpret_cast<char*>(bytes.data()), length));
}

std::string lowerFilename(const std::filesystem::path& path) {
    std::string name = path.filename().string();
    std::transform(name.begin(), name.end(), name.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return name;
}

bool isExpansionData(const std::filesystem::path& path) {
    return lowerFilename(path.parent_path()) == "data2";
}

// Keep a deterministic order; expansion archives are overlays, not replacements.
std::vector<std::filesystem::path> findGameFiles(const std::filesystem::path& root,
                                                  const std::string& wanted,
                                                  bool preferExpansion) {
    std::error_code ec;
    std::vector<std::filesystem::path> matches;
    for (std::filesystem::recursive_directory_iterator it(
             root, std::filesystem::directory_options::skip_permission_denied, ec), end;
         it != end; it.increment(ec)) {
        if (ec) { ec.clear(); continue; }
        if (it->is_regular_file(ec) && lowerFilename(it->path()) == wanted)
            matches.push_back(it->path());
    }
    auto rank = [preferExpansion](const std::filesystem::path& path) {
        if (isExpansionData(path)) return preferExpansion ? 0 : 2;
        if (lowerFilename(path.parent_path()) == "data") return preferExpansion ? 1 : 0;
        return preferExpansion ? 2 : 1;
    };
    std::sort(matches.begin(), matches.end(), [&](const auto& a, const auto& b) {
        if (rank(a) != rank(b)) return rank(a) < rank(b);
        if (a.string().size() != b.string().size()) return a.string().size() < b.string().size();
        return a.generic_string() < b.generic_string();
    });
    return matches;
}

struct ArchiveLayer {
    std::filesystem::path path;
    std::vector<std::uint8_t> bytes;
};

std::vector<ArchiveLayer> loadArchiveLayers(const std::filesystem::path& root,
                                            const std::string& wanted,
                                            bool preferExpansion) {
    std::vector<ArchiveLayer> layers;
    bool loadedBase = false, loadedExpansion = false;
    for (const auto& path : findGameFiles(root, wanted, preferExpansion)) {
        bool& loaded = isExpansionData(path) ? loadedExpansion : loadedBase;
        if (loaded) continue;
        ArchiveLayer layer{path, {}};
        if (!readBinaryFile(path, layer.bytes)) {
            SDL_Log("Cannot read archive: %s", path.string().c_str());
            continue;
        }
        layers.push_back(std::move(layer));
        loaded = true;
    }
    return layers;
}

bool findLayeredResource(const std::vector<ArchiveLayer>& layers, const char* extension,
                         std::uint32_t id, aoe::genie::ByteView& resource,
                         std::string* error = nullptr) {
    resource = {};
    std::string lastError = "No readable archive layer";
    for (const auto& layer : layers) {
        if (aoe::genie::findDrsResource({layer.bytes.data(), layer.bytes.size()},
                                         extension, id, resource, &lastError)) {
            if (error) error->clear();
            return true;
        }
    }
    if (error) *error = lastError;
    return false;
}

namespace inventory = aoe::inventory;
std::vector<inventory::ScenarioEntry> originalScenarios;
bool mapBrowser=false, originalExplore=false, inventoryOpen=false;
enum class InventoryPage { Files, Catalog, Midi, Scripts };
InventoryPage inventoryPage=InventoryPage::Files;
int exploreX=0,exploreY=0;
size_t mapIndex=0;
aoe::scenario::Map previewMap;
SDL_Texture* previewTexture=nullptr;
bool previewTextureDirty=true;
inventory::Inventory dataInventory;
std::future<inventory::Inventory> inventoryJob;
std::string pendingInventoryRoot;
bool inventoryReady=false,inventoryScanning=false,inventoryFailed=false;
std::size_t wavIndex=0,dbIndex=0,midiIndex=0,scriptIndex=0;
SDL_AudioDeviceID previewAudio=0;
const char* audioStatus="STOPPED";

// Java posts status from the UI thread, so late callbacks from old requests
// cannot change the status of the currently selected file.
std::mutex midiMutex;
std::int64_t midiToken=0;
int midiState=0;
bool midiRequested=false;
std::int64_t newMidiCommand(int state){
    std::lock_guard<std::mutex> lock(midiMutex);midiState=state;return ++midiToken;
}
void updateMidiState(std::int64_t token,int state){
    std::lock_guard<std::mutex> lock(midiMutex);
    if(token==midiToken&&state>=0&&state<=4)midiState=state;
}
const char* midiStatus(){
    std::lock_guard<std::mutex> lock(midiMutex);
    constexpr const char* labels[]{"STOPPED","PREPARING","PLAYING","FINISHED","PLAY FAILED"};
    return labels[midiState];
}
bool callMidiJava(std::int64_t token,const inventory::Bytes* bytes){
#ifdef __ANDROID__
    auto* env=static_cast<JNIEnv*>(SDL_AndroidGetJNIEnv());
    if(!env)return false;
    auto activity=static_cast<jobject>(SDL_AndroidGetActivity());
    if(!activity)return false;
    const auto klass=env->GetObjectClass(activity);
    bool ok=klass&&!env->ExceptionCheck();
    jbyteArray data=nullptr;
    if(ok){
        const auto method=env->GetMethodID(klass,bytes?"previewMidi":"stopMidiPreview",bytes?"([BJ)V":"(J)V");
        ok=method&&!env->ExceptionCheck();
        if(ok&&bytes){
            data=env->NewByteArray(static_cast<jsize>(bytes->size()));
            ok=data&&!env->ExceptionCheck();
            if(ok){
                env->SetByteArrayRegion(data,0,static_cast<jsize>(bytes->size()),
                                       reinterpret_cast<const jbyte*>(bytes->data()));
                ok=!env->ExceptionCheck();
                if(ok)env->CallVoidMethod(activity,method,data,static_cast<jlong>(token));
            }
        }else if(ok)env->CallVoidMethod(activity,method,static_cast<jlong>(token));
    }
    if(env->ExceptionCheck()){env->ExceptionClear();ok=false;}
    if(data)env->DeleteLocalRef(data);
    if(klass)env->DeleteLocalRef(klass);
    env->DeleteLocalRef(activity);
    return ok;
#else
    (void)token;(void)bytes;return false;
#endif
}
void stopMidiPreview(){
    const auto token=newMidiCommand(0);
    if(midiRequested){midiRequested=false;callMidiJava(token,nullptr);}
}

void stopPreviewAudio(){
    stopMidiPreview();
    if(previewAudio){SDL_CloseAudioDevice(previewAudio);previewAudio=0;}
    audioStatus="STOPPED";
}
void playPreviewAudio(){
    stopPreviewAudio();
    if(!inventoryReady||wavIndex>=dataInventory.previewWavs.size())return;
    inventory::Bytes bytes;
    if(!inventory::readPreviewWav(dataInventory.previewWavs[wavIndex],bytes)){
        audioStatus="FILE CHANGED";return;
    }
    if(!(SDL_WasInit(SDL_INIT_AUDIO)&SDL_INIT_AUDIO)&&SDL_InitSubSystem(SDL_INIT_AUDIO)!=0){audioStatus="AUDIO UNAVAILABLE";return;}
    SDL_AudioSpec spec{};
    Uint8* buffer=nullptr;Uint32 length=0;
    SDL_RWops* rw=SDL_RWFromConstMem(bytes.data(),static_cast<int>(bytes.size()));
    if(!rw||!SDL_LoadWAV_RW(rw,1,&spec,&buffer,&length)){
        audioStatus="WAV LOAD FAILED";return;
    }
    spec.callback=nullptr;spec.userdata=nullptr;
    previewAudio=SDL_OpenAudioDevice(nullptr,0,&spec,nullptr,0);
    if(!previewAudio||SDL_QueueAudio(previewAudio,buffer,length)!=0){
        SDL_FreeWAV(buffer);stopPreviewAudio();audioStatus="AUDIO PLAY FAILED";return;
    }
    SDL_FreeWAV(buffer);
    SDL_PauseAudioDevice(previewAudio,0);
    audioStatus="PLAYING";
}
void playMidiPreview(){
    stopPreviewAudio();
    if(!inventoryReady||midiIndex>=dataInventory.previewMidi.size())return;
    inventory::Bytes bytes;
    if(!inventory::readMidiPreview(dataInventory.previewMidi[midiIndex],bytes)){
        newMidiCommand(4);return;
    }
    const auto token=newMidiCommand(1);
    midiRequested=true;
    if(!callMidiJava(token,&bytes)){midiRequested=false;updateMidiState(token,4);}
}
void loadPreview(){
    previewMap={};previewTextureDirty=true;
    if(mapIndex>=originalScenarios.size())return;
    inventory::Bytes bytes;
    if(inventory::readScenario(originalScenarios[mapIndex],bytes))aoe::scenario::decode(bytes,previewMap);
}
// Worker returns a complete snapshot; only the SDL thread changes UI or audio.
void requestInventoryScan(const std::string& root){
    stopPreviewAudio();wavIndex=dbIndex=midiIndex=scriptIndex=0;inventoryPage=InventoryPage::Files;
    pendingInventoryRoot=root;inventoryReady=false;inventoryFailed=false;inventoryScanning=true;
    originalScenarios.clear();mapIndex=0;previewMap={};previewTextureDirty=true;
    dataInventory={};originalExplore=false;mapBrowser=true;
}
void pollInventoryScan(){
    if(inventoryJob.valid()&&inventoryJob.wait_for(std::chrono::seconds(0))==std::future_status::ready){
        try{
            auto result=inventoryJob.get();
            if(pendingInventoryRoot.empty()){
                dataInventory=std::move(result);
                originalScenarios=std::move(dataInventory.maps);
                inventoryReady=true;inventoryScanning=false;
                loadPreview();
                SDL_Log("Map previews available: %zu",originalScenarios.size());
            }
        }catch(...){
            if(pendingInventoryRoot.empty()){inventoryFailed=true;inventoryScanning=false;}
        }
    }
    if(!inventoryJob.valid()&&!pendingInventoryRoot.empty()){
        auto root=std::move(pendingInventoryRoot);pendingInventoryRoot.clear();
        try{inventoryJob=std::async(std::launch::async,[root]{return inventory::scan(root);});}
        catch(...){inventoryFailed=true;inventoryScanning=false;}
    }
    if(previewAudio&&SDL_GetQueuedAudioSize(previewAudio)==0)audioStatus="FINISHED";
}

using DatGraphic=aoe::catalog::Graphic;
std::vector<DatGraphic> datGraphics;

// Runtime counters describe the latest resource-loading attempt, not gameplay readiness.
struct ResourceDiagnostics {
    const char* status = "NO IMPORT PATH";
    std::size_t datGraphics = 0;
    std::size_t graphicsLayers = 0, interfaceLayers = 0;
    std::size_t paletteColors = 0;
    std::size_t spriteRoles = 0, spriteFrames = 0;
    std::size_t flatTerrainFrames = 0, otherTerrainShapes = 0;
};
ResourceDiagnostics resourceDiagnostics;
bool inspectDat(const std::filesystem::path& path) {
    inventory::Bytes compressed,decoded;
    aoe::catalog::Catalog catalog;
    std::error_code ec;const auto size=std::filesystem::file_size(path,ec);
    if(ec||size>32u*1024u*1024u||!readBinaryFile(path,compressed)||!aoe::catalog::inflateClassic(compressed,decoded)||
       !aoe::catalog::parse(decoded,catalog)||catalog.graphics.empty())return false;
    datGraphics=std::move(catalog.graphics);
    SDL_Log("DAT graphic catalog: %zu entries",datGraphics.size());
    return true;
}

bool loadImportedSprite(SDL_Renderer* renderer, const std::string& root) {
    resourceDiagnostics = {};
    resourceDiagnostics.status = "IMPORT STARTED";
    datGraphics.clear();
    bool preferExpansion = false;
    for (const auto& dat : findGameFiles(root, "empires.dat", true)) {
        if (inspectDat(dat)) {
            preferExpansion = isExpansionData(dat);
            break;
        }
        SDL_Log("DAT validation failed: %s", dat.string().c_str());
    }
    const auto interfaceLayers = loadArchiveLayers(root, "interfac.drs", preferExpansion);
    const auto graphicsLayers = loadArchiveLayers(root, "graphics.drs", preferExpansion);
    resourceDiagnostics.datGraphics = datGraphics.size();
    resourceDiagnostics.graphicsLayers = graphicsLayers.size();
    resourceDiagnostics.interfaceLayers = interfaceLayers.size();
    if (interfaceLayers.empty() || graphicsLayers.empty()) {
        resourceDiagnostics.status = "ARCHIVES MISSING";
        SDL_Log("AOE import: readable interface or graphics archives were not found.");
        return false;
    }
    std::string error;
    std::array<aoe::genie::Rgba, 256> palette{};
    std::size_t paletteSize = 0;
    // A partial expansion archive may omit the palette, so try each layer.
    for (const auto& layer : interfaceLayers) {
        aoe::genie::ByteView paletteResource;
        if (aoe::genie::findDrsResource({layer.bytes.data(), layer.bytes.size()}, "anib", 50500,
                                        paletteResource, &error) &&
            aoe::genie::parseJascPalette(paletteResource, palette, paletteSize, &error)) break;
        paletteSize = 0;
    }
    resourceDiagnostics.paletteColors = paletteSize;
    if (!paletteSize) {
        resourceDiagnostics.status = "PALETTE INVALID";
        SDL_Log("AOE palette lookup or parse failed: %s", error.c_str());
        return false;
    }
    SDL_Log("AOE archive layers: graphics=%zu interface=%zu expansion=%s",
            graphicsLayers.size(), interfaceLayers.size(), preferExpansion ? "yes" : "no");
    for(auto& tiles:g_terrain){for(auto* tex:tiles)SDL_DestroyTexture(tex);tiles.clear();}
    const auto terrainLayers = loadArchiveLayers(root, "terrain.drs", preferExpansion);
    if (!terrainLayers.empty()) {
        for (unsigned i=0; i<g_terrain.size(); ++i) {
            aoe::genie::ByteView tile;
            if (!findLayeredResource(terrainLayers, "pls",15000+i,tile,&error)) continue;
            unsigned incompatibleFrames = 0;
            for(unsigned frame=0;frame<25;++frame) {
                aoe::genie::SlpFrame f;
                if(!aoe::genie::decodeSlpFrame(tile,frame,1,palette,paletteSize,f,&error)) break;
                // Accept only the exact opaque diamond footprint. Sloped
                // frames can have the same dimensions and leave gaps.
                if(!aoe::terrain::isFlatDiamond(f)) {
                    ++incompatibleFrames;
                    continue;
                }
                SDL_Surface* surf=SDL_CreateRGBSurfaceWithFormatFrom(f.rgba.data(),f.width,f.height,32,f.width*4,SDL_PIXELFORMAT_RGBA32);
                if (!surf) continue;
                SDL_Texture* tex=SDL_CreateTextureFromSurface(renderer,surf);
                SDL_FreeSurface(surf);
                if (!tex) continue;
                SDL_SetTextureBlendMode(tex,SDL_BLENDMODE_BLEND);
                g_terrain[i].push_back(tex);
            }
            resourceDiagnostics.flatTerrainFrames += g_terrain[i].size();
            resourceDiagnostics.otherTerrainShapes += incompatibleFrames;
            SDL_Log("Flat terrain bank %u: %zu loaded, %u incompatible shapes skipped",
                    i,g_terrain[i].size(),incompatibleFrames);
        }
    }
    // Optional private asset mapping: eight roles, one SLP ID per line.
    // Villager idle/walk, soldier idle/walk, enemy idle/walk, house, town.
    clearSprites();
    std::ifstream mapping(std::filesystem::path(root)/"sprites.txt");
    // Conservative name matching; ambiguous roles retain placeholder art.
    const std::array<std::vector<std::string>,21> aliases{{
        {"fidget basic"},
        {"walk basic"},
        {"fidget inf1"},
        {"walk inf1"},
        {"fidget inf1"},
        {"walk inf1"},
        {"house"},
        {"towncentr1"},
        {"battle inf1"}, {"battle inf1"},
        {"man chop"}, {"man ore"},
        {"man ore"}, {"man forager"}, {"barrack1"}, {"house constr"}, {"house dest"}, {"tree01"}, {"mine-gold"}, {"mine-stone"}, {"forage-berry"}
    }};
    for(std::size_t role=0;role<spriteSets.size();++role) {
        auto& set=spriteSets[role];
        unsigned id=0, frameLimit=32;
        spriteFrameMs[role]=120;
        spriteAngles[role]=1; spriteStride[role]=0;
        if(!(mapping>>id)) {
            const DatGraphic* match=nullptr;
            bool ambiguous=false;
            for(const auto& g:datGraphics) {
                std::string name=g.name;
                std::transform(name.begin(),name.end(),name.begin(),[](unsigned char c){return char(std::tolower(c));});
                while(!name.empty() && name.back()==' ')name.pop_back();
                if(g.slp<=0 || std::find(aliases[role].begin(),aliases[role].end(),name)==aliases[role].end())continue;
                if(match && match->slp!=g.slp)ambiguous=true;
                match=&g;
            }
            if(match && !ambiguous)id=unsigned(match->slp);
        }
        for(const auto& g:datGraphics)if(id && g.slp==int(id)){
            if(g.frames && g.frames<=32 && g.angles==8 && (role<6 || (role>=8 && role<=13))){spriteStride[role]=g.frames; spriteAngles[role]=8; frameLimit=g.frames*8;}
            else if(role==15 && g.frames==1 && g.angles==4)frameLimit=4;
            else if(g.frames)frameLimit=std::min(32u,g.frames);
            if(std::isfinite(g.seconds)&&g.seconds>0) spriteFrameMs[role]=unsigned(std::clamp(g.seconds*1000.f,40.f,1000.f));
            break;
        }
        SDL_Log("Sprite role %zu: SLP %u",role,id);
        aoe::genie::ByteView slp;
        if(!id || !findLayeredResource(graphicsLayers,"pls",id,slp,&error)) continue;
        for(unsigned i=0;i<frameLimit;++i) {
            aoe::genie::SlpFrame f;
            if(!aoe::genie::decodeSlpFrame(slp,i,(role==4||role==5||role==9)?2:1,palette,paletteSize,f,&error)) break;
            if(f.width>512||f.height>512) break;
            SDL_Surface* surf=SDL_CreateRGBSurfaceWithFormatFrom(f.rgba.data(),f.width,f.height,32,f.width*4,SDL_PIXELFORMAT_RGBA32);
            if(!surf)break;
            SDL_Texture* tex=SDL_CreateTextureFromSurface(renderer,surf);
            SDL_FreeSurface(surf);
            if(!tex)break;
            SDL_SetTextureBlendMode(tex,SDL_BLENDMODE_BLEND);
            set.push_back({tex,int(f.width),int(f.height),f.hotspotX,f.hotspotY});
        }
    }
    const auto loadedRoles = std::count_if(spriteSets.begin(), spriteSets.end(),
                                           [](const auto& set) { return !set.empty(); });
    resourceDiagnostics.spriteRoles = static_cast<std::size_t>(loadedRoles);
    for (const auto& set : spriteSets) resourceDiagnostics.spriteFrames += set.size();
    resourceDiagnostics.status =
        resourceDiagnostics.datGraphics && resourceDiagnostics.spriteRoles == spriteSets.size()
        && resourceDiagnostics.flatTerrainFrames ? "DATA DECODED" : "PARTIAL DATA";
    SDL_Log("AOE sprite roles loaded: %zu/%zu",static_cast<std::size_t>(loadedRoles),spriteSets.size());
    return true;
}
bool drawAsset(SDL_Renderer* renderer,int role,int x,int y,bool animate,int facing=0) {
    auto& frames=spriteSets[role];
    if(frames.empty())return false;
    std::size_t stride=spriteStride[role], start=0, count=frames.size();
    if(stride && frames.size()>=stride*spriteAngles[role]){
        start=(unsigned(facing)%spriteAngles[role])*stride; count=stride;
    } else if(stride) count=std::min(stride,frames.size());
    auto& f=frames[start+(animate?(SDL_GetTicks()/spriteFrameMs[role])%count:0)];
    SDL_Rect dst{x-f.hx,y-f.hy,f.w,f.h};
    SDL_RenderCopy(renderer,f.texture,nullptr,&dst);
    return true;
}

// Small dependency-free bitmap font for the prototype HUD.
void hudText(SDL_Renderer* r,int x,int y,const std::string& value,int scale=2){
    const char* alphabet="0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ /-:";
    const unsigned glyphs[]={0x7b6f,0x2492,0x73e7,0x73cf,0x5bc9,0x79cf,0x79ef,0x7249,0x7bef,0x7bcf,
    0x2bed,0x6bae,0x3923,0x6b6e,0x79e7,0x79e4,0x396b,0x5bed,0x7497,0x124e,0x5bad,0x4927,0x5fed,0x5fed,0x2b6a,0x6ba4,0x2b7b,0x6bad,0x39ce,0x7492,0x5b6f,0x5b6a,0x5bfd,0x5aad,0x5a92,0x72a7,0,0x12a4,0x01c0,0x0410};
    for(char c:value){
        const char* p=std::strchr(alphabet,c);
        if(p){unsigned bits=glyphs[p-alphabet];for(int j=0;j<15;++j)if(bits&(1u<<(14-j)))fill(r,x+(j%3)*scale,y+(j/3)*scale,scale,scale,{240,225,190,255});}
        x+=4*scale;
    }
}
// Keep this panel separate from the map preview and avoid showing resource IDs.
void drawResourceDiagnostics(SDL_Renderer* r) {
    const auto& d = resourceDiagnostics;
    constexpr int x = 710;
    hudText(r,x,120,"DATA STATUS");
    hudText(r,x,150,d.status);
    hudText(r,x,184,"DAT GRAPHICS "+std::to_string(d.datGraphics));
    hudText(r,x,206,"GRAPHICS DRS "+std::to_string(d.graphicsLayers));
    hudText(r,x,228,"INTERFACE DRS "+std::to_string(d.interfaceLayers));
    hudText(r,x,250,"PALETTE "+std::to_string(d.paletteColors));
    hudText(r,x,272,"SPRITE ROLES "+std::to_string(d.spriteRoles)+"/"+std::to_string(spriteSets.size()));
    hudText(r,x,294,"SPRITE FRAMES "+std::to_string(d.spriteFrames));
    hudText(r,x,316,"FLAT TILES "+std::to_string(d.flatTerrainFrames));
    hudText(r,x,338,"OTHER SHAPES "+std::to_string(d.otherTerrainShapes));
    hudText(r,x,360,"SCENARIOS "+std::to_string(originalScenarios.size()));
    hudText(r,x,400,"PREVIEW ONLY");
}

bool isoPreview=false;
// Build a diagnostic color texture only when the selected map changes.
// A single scaled SDL copy replaces up to 129600 per-pixel draw calls each frame.
void refreshPreviewTexture(SDL_Renderer* r) {
    if(!previewTextureDirty)return;
    previewTextureDirty=false;
    if(previewTexture){SDL_DestroyTexture(previewTexture);previewTexture=nullptr;}
    const auto& m=previewMap;
    if(!m.width||!m.height||m.tiles.size()!=3ull*m.width*m.height)return;
    std::vector<uint8_t> pixels(4ull*m.width*m.height);
    for(std::size_t i=0;i<pixels.size()/4;++i){
        unsigned t=m.tiles[3*i],e=m.tiles[3*i+1];
        pixels[4*i]=uint8_t(40+(t*53)%160);
        pixels[4*i+1]=uint8_t(45+(t*31)%160);
        pixels[4*i+2]=uint8_t(40+(t*71+e*9)%160);
        pixels[4*i+3]=255;
    }
    previewTexture=SDL_CreateTexture(r,SDL_PIXELFORMAT_RGBA32,SDL_TEXTUREACCESS_STATIC,int(m.width),int(m.height));
    if(previewTexture && SDL_UpdateTexture(previewTexture,nullptr,pixels.data(),int(m.width)*4)!=0){
        SDL_DestroyTexture(previewTexture);
        previewTexture=nullptr;
    }
}
constexpr ui::Rect inventoryButton{710,66,220,38};
constexpr ui::Rect inventoryBack{780,7,166,38};
constexpr ui::Rect catalogButton{345,7,142,38},midiButton{497,7,130,38},scriptButton{637,7,133,38},localWavsButton{340,368,230,38},archiveWavsButton{585,368,230,38};
// Jump directly between the two groups, without changing scenario data.
constexpr ui::Rect standaloneJump{22,390,220,38},campaignJump{22,434,220,38};
constexpr ui::Rect wavPrev{24,466,190,50},wavPlay{230,466,190,50},
                   wavStop{436,466,190,50},wavNext{642,466,190,50};
void inventoryButtonDraw(SDL_Renderer* r,ui::Rect rect,const std::string& label,bool enabled=true){
    fill(r,rect.x,rect.y,rect.w,rect.h,enabled?Color{47,89,91,255}:Color{54,60,59,255});
    hudText(r,rect.x+12,rect.y+14,label,2);
}
std::string hudFilename(const std::filesystem::path& path,std::size_t length){
    auto label=path.filename().string();
    std::transform(label.begin(),label.end(),label.begin(),[](unsigned char c){
        const auto upper=static_cast<char>(std::toupper(c));
        return (upper>='A'&&upper<='Z')||(upper>='0'&&upper<='9')?upper:'-';
    });
    return label.substr(0,length);
}
void drawCatalogScreen(SDL_Renderer* r){
    fill(r,0,0,kWidth,kHeight,{24,29,27,255});
    fill(r,0,0,kWidth,55,{29,48,53,255});
    hudText(r,24,20,"DATABASE REFERENCES",3);
    inventoryButtonDraw(r,inventoryBack,"BACK");
    if(!inventoryReady||dataInventory.databases.empty()){hudText(r,24,100,"NO COMPATIBLE DATABASE CATALOG");return;}
    const auto& d=dataInventory.databases[dbIndex];
    hudText(r,24,80,hudFilename(d.path.parent_path(),24)+" / "+hudFilename(d.path,50),2);
    hudText(r,24,120,"SOUND GROUPS "+std::to_string(d.sounds),3);
    hudText(r,24,172,"UNIQUE SLP IDS "+std::to_string(d.graphicLinked)+"/"+std::to_string(d.graphicRefs),3);
    hudText(r,24,218,"UNIQUE WAV IDS "+std::to_string(d.waveLinked)+"/"+std::to_string(d.waveRefs),3);
    hudText(r,24,278,"MATCHED HEADERS IN SAME DIRECTORY OR SIBLING BASE",2);
    hudText(r,24,306,"MISSING IDS MAY BE EXTERNAL OR UNSUPPORTED",2);
    hudText(r,24,334,"NOT UNIT STATS OR TECHNOLOGY DATA",2);
    hudText(r,24,406,std::to_string(dbIndex+1)+"/"+std::to_string(dataInventory.databases.size()),3);
    inventoryButtonDraw(r,wavPrev,"PREVIOUS",dbIndex>0);
    inventoryButtonDraw(r,wavNext,"NEXT",dbIndex+1<dataInventory.databases.size());
}
void drawMidiScreen(SDL_Renderer* r){
    fill(r,0,0,kWidth,kHeight,{24,29,27,255});
    fill(r,0,0,kWidth,55,{29,48,53,255});
    hudText(r,24,20,"LOCAL MIDI PREVIEW",3);
    inventoryButtonDraw(r,inventoryBack,"BACK");
    const auto& entries=dataInventory.previewMidi;
    hudText(r,24,82,"EVENT STREAMS "+std::to_string(dataInventory.midiEvents.valid)+"/"+std::to_string(dataInventory.midiEvents.seen));
    if(entries.empty()){hudText(r,24,130,"NO SUPPORTED MIDI PREVIEWS",3);return;}
    const auto& e=entries[midiIndex];
    hudText(r,24,122,hudFilename(e.path,90),2);
    hudText(r,24,165,"FORMAT "+std::to_string(e.info.format)+" - TRACKS "+std::to_string(e.info.tracks),3);
    hudText(r,24,211,"EVENTS "+std::to_string(e.info.events),3);
    hudText(r,24,257,"DURATION MS "+std::to_string(e.info.durationMs),3);
    hudText(r,24,306,"ANDROID PLAYBACK - LOCAL FILE - NO AUTOPLAY");
    hudText(r,24,362,midiStatus(),3);
    hudText(r,444,362,std::to_string(midiIndex+1)+"/"+std::to_string(entries.size()),3);
    inventoryButtonDraw(r,wavPrev,"PREVIOUS",midiIndex>0);
    inventoryButtonDraw(r,wavPlay,"PLAY");
    inventoryButtonDraw(r,wavStop,"STOP");
    inventoryButtonDraw(r,wavNext,"NEXT",midiIndex+1<entries.size());
}
void drawScriptScreen(SDL_Renderer* r){
    fill(r,0,0,kWidth,kHeight,{24,29,27,255});
    fill(r,0,0,kWidth,55,{29,48,53,255});
    hudText(r,24,20,"SCRIPT FILE INSPECTOR",3);
    inventoryButtonDraw(r,inventoryBack,"BACK");
    const auto& entries=dataInventory.scripts;
    hudText(r,24,82,"AI TEXT "+std::to_string(dataInventory.ai.valid)+"/"+std::to_string(dataInventory.ai.seen)+
            " - PER TEXT "+std::to_string(dataInventory.per.valid)+"/"+std::to_string(dataInventory.per.seen));
    if(entries.empty()){hudText(r,24,130,"NO VALID TEXT FILES",3);return;}
    const auto& e=entries[scriptIndex];
    hudText(r,24,122,hudFilename(e.path,90),2);
    hudText(r,24,165,std::string(e.per?"PER":"AI")+" - BYTES "+std::to_string(e.bytes),3);
    hudText(r,24,211,"LINES "+std::to_string(e.lines)+" - NONBLANK "+std::to_string(e.nonblank),3);
    hudText(r,24,257,"LONGEST LINE "+std::to_string(e.longestLine)+" BYTES",3);
    hudText(r,24,306,"TEXT METADATA ONLY - NO SCRIPT EXECUTION");
    hudText(r,24,362,std::to_string(scriptIndex+1)+"/"+std::to_string(entries.size()),3);
    inventoryButtonDraw(r,localWavsButton,"AI",!entries.front().per);
    inventoryButtonDraw(r,archiveWavsButton,"PER",entries.back().per);
    inventoryButtonDraw(r,wavPrev,"PREVIOUS",scriptIndex>0);
    inventoryButtonDraw(r,wavNext,"NEXT",scriptIndex+1<entries.size());
}
void drawInventoryScreen(SDL_Renderer* r){
    fill(r,0,0,kWidth,kHeight,{24,29,27,255});
    fill(r,0,0,kWidth,55,{29,48,53,255});
    hudText(r,24,20,"IMPORTED FILE CHECKS",3);
    inventoryButtonDraw(r,catalogButton,"CATALOG",inventoryReady);
    inventoryButtonDraw(r,midiButton,"MIDI",inventoryReady);
    inventoryButtonDraw(r,scriptButton,"SCRIPTS",inventoryReady);
    inventoryButtonDraw(r,inventoryBack,"BACK");
    if(!inventoryReady){
        hudText(r,24,95,inventoryScanning?"SCANNING LOCAL FILES":inventoryFailed?"SCAN FAILED":"NO IMPORT DATA",3);return;
    }
    const auto& d=dataInventory;
    auto counts=[&](int x,int y,const std::string& label,inventory::Count c){
        hudText(r,x,y,label+" "+std::to_string(c.valid)+"/"+std::to_string(c.seen));
    };
    hudText(r,24,70,"STRUCTURE VALID / FOUND",2);
    counts(24,101,"DATABASE VERSION",{d.datCatalog.seen,d.dat.valid});
    counts(24,127,"DRS TABLES",d.drs);
    counts(24,153,"SCN HEADERS",d.scenario);
    counts(24,179,"CPN CPX TABLES",d.campaign);
    counts(24,205,"PCM WAV",d.wav);
    counts(24,231,"MIDI EVENTS",d.midiEvents);
    counts(24,257,"AI TEXT",d.ai);
    counts(24,283,"PER TEXT",d.per);
    hudText(r,444,101,"DRS ENTRIES "+std::to_string(d.drsEntries));
    hudText(r,444,127,"SLP HEADERS "+std::to_string(d.drsSlpHeaders)+"/"+std::to_string(d.slpEntries));
    hudText(r,444,153,"DRS PCM WAV "+std::to_string(d.drsPcmWaves)+"/"+std::to_string(d.drsWaveEntries));
    hudText(r,444,179,"CAMPAIGN HEADERS "+std::to_string(d.campaignClassicHeaders)+"/"+std::to_string(d.campaignMembers));
    hudText(r,444,205,"STANDALONE MAPS "+std::to_string(d.standaloneMaps));
    hudText(r,444,231,"CAMPAIGN MAPS "+std::to_string(d.campaignMaps));
    hudText(r,444,257,"MAPS WITH OBJECTS "+std::to_string(d.mapsWithObjects)+"/"+std::to_string(originalScenarios.size()));
    hudText(r,444,283,"READ ERRORS "+std::to_string(d.readErrors));
    hudText(r,24,310,"OTHER DAT "+std::to_string(d.auxiliaryDat)+" - CATALOG "+std::to_string(d.datCatalog.valid)+"/"+std::to_string(d.datCatalog.seen));
    hudText(r,24,334,d.incomplete||d.mapsLimited||d.audioLimited||d.midiLimited||d.scriptLimited?"SCAN LIMITED - COUNTS PARTIAL":"READ ONLY - AI NOT EXECUTED");
    hudText(r,24,382,"WAV PREVIEW",3);
    inventoryButtonDraw(r,localWavsButton,"FILES "+std::to_string(d.standaloneWavs),d.standaloneWavs>0);
    inventoryButtonDraw(r,archiveWavsButton,"DRS "+std::to_string(d.archiveWavs),d.archiveWavs>0);
    const bool hasWav=!d.previewWavs.empty();
    hudText(r,24,420,hasWav?std::to_string(wavIndex+1)+"/"+std::to_string(d.previewWavs.size()):"NONE");
    hudText(r,444,420,audioStatus);
    if(hasWav){
        const auto& a=d.previewWavs[wavIndex];
        auto label=hudFilename(a.path,68);
        if(a.size)label+=" / ID "+std::to_string(a.id);
        hudText(r,24,444,label);
    }
    inventoryButtonDraw(r,wavPrev,"PREVIOUS",hasWav);
    inventoryButtonDraw(r,wavPlay,"PLAY",hasWav);
    inventoryButtonDraw(r,wavStop,"STOP",hasWav);
    inventoryButtonDraw(r,wavNext,"NEXT",hasWav);
}

void drawMapBrowser(SDL_Renderer* r){
    fill(r,0,0,960,540,{24,29,27,255});
    fill(r,0,0,960,55,{29,48,53,255});
    hudText(r,24,20,"IMPORTED MAPS",3);
    fill(r,382,7,160,37,{47,89,91,255});
    fill(r,552,7,220,37,{47,89,91,255});
    fill(r,782,7,164,37,{70,79,96,255});
    hudText(r,400,20,"EXPLORE",2);
    hudText(r,568,20,isoPreview?"TOP VIEW":"ISO VIEW",2);
    hudText(r,798,20,"FIELD TEST",2);
    drawResourceDiagnostics(r);
    inventoryButtonDraw(r,inventoryButton,"FILES");
    if(originalScenarios.empty()){hudText(r,30,100,inventoryScanning?"SCANNING LOCAL FILES":"NO SUPPORTED MAPS");return;}
    const auto& entry=originalScenarios[mapIndex];
    auto name=hudFilename(entry.path,65);
    if(entry.member)name+=" / "+std::to_string(entry.member);
    hudText(r,30,65,name);
    inventoryButtonDraw(r,standaloneJump,"SCN SCX "+std::to_string(dataInventory.standaloneMaps),dataInventory.standaloneMaps>0);
    inventoryButtonDraw(r,campaignJump,"CPN CPX "+std::to_string(dataInventory.campaignMaps),dataInventory.campaignMaps>0);
    hudText(r,30,90,std::to_string(previewMap.width)+" X "+std::to_string(previewMap.height));
    int previewX=300,previewY=120,previewW=360,previewH=360;
    if(previewMap.width&&previewMap.height){
        const auto& m=previewMap;
        if(m.width>=m.height){previewH=std::max(1,int(360ull*m.height/m.width));previewY+=(360-previewH)/2;}
        else{previewW=std::max(1,int(360ull*m.width/m.height));previewX+=(360-previewW)/2;}
        fill(r,290,110,380,380,{12,24,27,255});
        if(isoPreview){
            const float scale=350.f/(m.width+m.height);
            for(unsigned y=0;y<m.height;++y)for(unsigned x=0;x<m.width;++x){
                unsigned t=m.tiles[3*(y*m.width+x)],e=m.tiles[3*(y*m.width+x)+1];
                int px=int(300+(x+float(m.height)-y)*scale),py=int(120+(x+y)*scale*.5f-e*scale*.25f);
                fill(r,px,py,std::max(1,int(scale+1)),std::max(1,int(scale*.5f+1)),{Uint8(40+(t*53)%160),Uint8(45+(t*31)%160),Uint8(40+(t*71+e*9)%160),255});
            }
        }else{
            refreshPreviewTexture(r);
            if(previewTexture){
                SDL_Rect destination{previewX,previewY,previewW,previewH};
                SDL_RenderCopy(r,previewTexture,nullptr,&destination);
            }else hudText(r,previewX,previewY,"PREVIEW TEXTURE ERROR");
        }
    }
    if(previewMap.width&&previewMap.height){
        const auto& m=previewMap;
        const std::array<Color,9> colors{{{170,170,170,255},{70,130,255,255},{255,70,70,255},{240,220,70,255},{160,90,60,255},{70,220,200,255},{180,100,220,255},{255,150,50,255},{240,240,240,255}}};
        std::array<unsigned,9> counts{};
        for(const auto& o:m.objects){
            if(o.owner>=9)continue;
            ++counts[o.owner];
            if(o.x<0||o.y<0||o.x>=m.width||o.y>=m.height)continue;
            int x=previewX+int(o.x*previewW/m.width),y=previewY+int(o.y*previewH/m.height);
            if(isoPreview){float scale=350.f/(m.width+m.height);x=int(300+(o.x+m.height-o.y)*scale);y=int(120+(o.x+o.y)*scale*.5f);}
            fill(r,x,y,1,1,colors[o.owner]);
        }
        hudText(r,30,130,m.objectsValid?"OBJECTS "+std::to_string(m.objects.size()):"OBJECT DATA INVALID");
        for(unsigned i=0;i<9;++i){
            fill(r,30,160+int(i)*24,10,10,colors[i]);
            hudText(r,48,160+int(i)*24,std::to_string(i)+": "+std::to_string(counts[i]));
        }
    }else hudText(r,30,130,"MAP DECODE FAILED");
    fill(r,22,494,220,40,{47,89,91,255});
    fill(r,718,494,220,40,{47,89,91,255});
    hudText(r,36,507,"PREVIOUS",3);
    hudText(r,410,505,std::to_string(mapIndex+1)+"/"+std::to_string(originalScenarios.size()),3);
    hudText(r,800,507,"NEXT",3);
}
void drawOriginalExplore(SDL_Renderer* r){
    fill(r,0,0,kWidth,kHeight,{24,29,27,255});
    const auto& m=previewMap;
    SDL_Rect clip{0,65,kWidth,475};SDL_RenderSetClipRect(r,&clip);
    for(unsigned y=0;y<m.height;++y)for(unsigned x=0;x<m.width;++x){
        size_t i=3*(y*m.width+x);
        int px=480+exploreX+(int(x)-int(y))*20,py=85+exploreY+(int(x)+int(y))*10-int(m.tiles[i+1])*4;
        if(px<-20||px>kWidth+20||py<45||py>kHeight+20)continue;
        unsigned t=m.tiles[i],e=m.tiles[i+1];
        SDL_SetRenderDrawColor(r,40+(t*53)%160,45+(t*31)%160,40+(t*71+e*9)%160,255);
        for(int dy=-10;dy<=10;++dy){int half=20-2*std::abs(dy);SDL_RenderDrawLine(r,px-half,py+dy,px+half,py+dy);}
    }
    for(const auto& o:m.objects){
        if(o.x<0||o.y<0||o.x>=m.width||o.y>=m.height)continue;
        int px=int(480+exploreX+(o.x-o.y)*20),py=int(85+exploreY+(o.x+o.y)*10);
        if(px>=0&&px<kWidth&&py>=65&&py<kHeight)fill(r,px-2,py-2,4,4,o.owner==0?Color{190,190,190,255}:Color{70,140,255,255});
    }
    SDL_RenderSetClipRect(r,nullptr);
    hudText(r,20,20,"ORIGINAL TERRAIN - EXPLORE ONLY",2);hudText(r,820,20,"BACK",3);
}
std::vector<uint8_t> explored(kColumns*kRows,0),visible(kColumns*kRows,0);
bool seenAt(float x,float y,bool current){
    int tx=int(std::lround(x)),ty=int(std::lround(y));
    if(tx<0||ty<0||tx>=kColumns||ty>=kRows)return false;
    return (current?visible:explored)[ty*kColumns+tx];
}
void updateVision(){
    const auto cells=static_cast<size_t>(kColumns)*kRows;
    if(explored.size()!=cells)explored.assign(cells,0);
    visible.assign(cells,0);
    auto reveal=[](float x,float y,int radius){
        for(int ty=std::max(0,int(std::floor(y))-radius);ty<std::min(kRows,int(std::ceil(y))+radius+1);++ty)
            for(int tx=std::max(0,int(std::floor(x))-radius);tx<std::min(kColumns,int(std::ceil(x))+radius+1);++tx)
            if((tx-x)*(tx-x)+(ty-y)*(ty-y)<=radius*radius){
                visible[ty*kColumns+tx]=true;explored[ty*kColumns+tx]=true;
            }
    };
    reveal(townX,townY,5);
    for(const auto& d:defenses)if(d.hp>0&&d.tower)reveal(d.x,d.y,6);
    for(const auto& u:units)if(u.hp>0)reveal(u.x,u.y,u.soldier?5:4);
    for(const auto& h:houses)if(h.hp>0&&h.progress>=1.f)reveal(h.x,h.y,3);
    if(barracks)reveal(2,7,4);
}
bool commandActive(const ui::Command& c) {
    if(c.legacyY==515){
        if(c.legacyX==80)return groupSelect;
        if(c.legacyX==690)return boxSelect;
        if(c.legacyX==308)return placingHouse;
        if(c.legacyX==449)return placingFarm;
        if(c.legacyX==545)return ageTimer>0;
    }
    if(c.legacyY==53){
        if(c.legacyX==75)return placingDepot==1;
        if(c.legacyX==185)return placingDepot==2;
    }
    if(c.legacyY==73){
        if(c.legacyX==660)return placingDefense==1;
        if(c.legacyX==780)return placingDefense==2;
        if(c.legacyX<382)return researchKind==(c.legacyX-22)/120;
    }
    return false;
}

void drawUiButton(SDL_Renderer* r,ui::Rect rect,const std::string& label,bool active=false) {
    fill(r,rect.x,rect.y,rect.w,rect.h,active?Color{45,109,104,255}:Color{42,56,65,255});
    fill(r,rect.x,rect.y+rect.h-3,rect.w,3,active?Color{104,204,177,255}:Color{65,84,94,255});
    const int scale=label.size()*8+10<=std::size_t(rect.w)?2:1;
    hudText(r,rect.x+std::max(4,(rect.w-int(label.size())*4*scale)/2),
            rect.y+(rect.h-5*scale)/2,label,scale);
}

void drawPrototypeHud(SDL_Renderer* r) {
    fill(r,0,0,kWidth,43,{25,39,47,255});
    const std::array<std::string,6> values{{
        std::to_string(livingPopulation())+"/"+std::to_string(populationLimit),
        std::to_string(stock[0]),std::to_string(stock[1]),std::to_string(stock[2]),
        std::to_string(stock[3]),std::to_string(age)}};
    const char* names[]={"POP","WOOD","GOLD","STONE","FOOD","AGE"};
    const Color accents[]={{130,173,212,255},{111,183,127,255},{218,177,80,255},
                           {153,169,178,255},{224,135,112,255},{123,201,181,255}};
    for(int i=0;i<6;++i){
        const int x=22+i*127;
        fill(r,x,5,120,36,{37,53,61,255});
        fill(r,x,5,3,36,accents[i]);
        hudText(r,x+10,9,names[i],1);
        hudText(r,x+10,21,values[i],2);
    }
    drawUiButton(r,ui::mapButton,"MAP LIBRARY");
    fill(r,ui::commandPanel.x,ui::commandPanel.y,ui::commandPanel.w,ui::commandPanel.h,{25,39,47,255});
    for(unsigned i=0;i<ui::pageNames.size();++i)
        drawUiButton(r,ui::tabRect(i),ui::pageNames[i],static_cast<unsigned>(commandPage)==i);
    const auto commands=ui::commands(commandPage);
    for(unsigned i=0;i<commands.count;++i)
        drawUiButton(r,ui::actionRect(i,commands.count),commands.data[i].label,commandActive(commands.data[i]));
    hudText(r,30,52,"FIELD TEST",1);
    if(training>0)hudText(r,160,52,"TRAIN "+std::to_string(int(std::ceil(training))),1);
    if(researchKind>=0)hudText(r,320,52,"RESEARCH "+std::to_string(int(std::ceil(researchTimer))),1);
    if(ageTimer>0)hudText(r,490,52,"AGE "+std::to_string(int(std::ceil(ageTimer))),1);
    if(matchResult){
        fill(r,350,205,260,40,matchResult>0?Color{40,120,80,255}:Color{150,60,55,255});
        hudText(r,390,220,matchResult>0?"VICTORY":"DEFEAT",3);
    }
}

void drawScene(SDL_Renderer* renderer, SDL_Texture* world, int selectedX, int selectedY, int taps) {
    fill(renderer, 0, 0, kWidth, kHeight, {24, 29, 27, 255});

    updateVision();
    // Isometric diagnostic map. Original terrain IDs are not yet mapped.
    fill(renderer, ui::viewport.x,ui::viewport.y,ui::viewport.w,ui::viewport.h, {15, 19, 17, 255});
    SDL_Rect viewport{ui::viewport.x,ui::viewport.y,ui::viewport.w,ui::viewport.h};
    bool offscreen=world && SDL_SetRenderTarget(renderer,world)==0;
    if(offscreen){SDL_SetRenderDrawColor(renderer,15,19,17,255);SDL_RenderClear(renderer);}
    SDL_RenderSetClipRect(renderer, offscreen?nullptr:&viewport);
    for (int y = 0; y < kRows; ++y) {
        for (int x = 0; x < kColumns; ++x) {
            int px = 480+cameraX+ (x-y-8)*20;
            int py = 85+cameraY+ (x+y)*10;
            if(px < -64 || px > kWidth+64 || py < -64 || py > kHeight+64)continue;
            Color c = seenAt(x,y,false)?tileColor(x,y):Color{8,10,9,255};
            SDL_SetRenderDrawColor(renderer,c.r,c.g,c.b,c.a);
            for(int dy=-10;dy<=10;++dy) {
                int half=20-2*std::abs(dy);
                SDL_RenderDrawLine(renderer,px-half,py+dy,px+half,py+dy);
            }
            // Diagnostic texture mapping; exact terrain semantics require DAT parsing.
            bool water=(x>21&&y<5)||(x>24&&y<9);
            unsigned index = (x+y)%7==0 ? 1u : 0u;
            // Water retains its explicit color until terrain semantics are verified.
            if(!water && !g_terrain[index].empty() && seenAt(x,y,false)) {
                SDL_Rect dst{px-20,py-10,41,21};
                unsigned variant=(unsigned(x)*73856093u ^ unsigned(y)*19349663u)%g_terrain[index].size();
                SDL_RenderCopy(renderer,g_terrain[index][variant],nullptr,&dst);
            }
            if(seenAt(x,y,false)&&!seenAt(x,y,true)){
                SDL_SetRenderDrawBlendMode(renderer,SDL_BLENDMODE_BLEND);
                SDL_SetRenderDrawColor(renderer,0,0,0,135);
                for(int dy=-10;dy<=10;++dy){int half=20-2*std::abs(dy);SDL_RenderDrawLine(renderer,px-half,py+dy,px+half,py+dy);}
                SDL_SetRenderDrawBlendMode(renderer,SDL_BLENDMODE_NONE);
            }
            if(x==selectedX && y==selectedY) {
                SDL_SetRenderDrawColor(renderer,245,220,139,255);
                SDL_Point outline[]={{px,py-10},{px+20,py},{px,py+10},{px-20,py},{px,py-10}};
                SDL_RenderDrawLines(renderer,outline,5);
            }
        }
    }
    const int bx=480+cameraX+(townX-townY-8)*20, by=85+cameraY+(townX+townY)*10;
    fill(renderer,bx-20,by-48,40,4,{90,40,40,255});fill(renderer,bx-20,by-48,40*townHP/300,4,{65,185,75,255});
    if(!drawAsset(renderer,7,bx,by,false)) {
    fill(renderer,bx-17,by-24,34,24,{145,115,75,255});
    fill(renderer,bx-20,by-30,40,8,{92,63,38,255});
    fill(renderer,bx-4,by-13,8,13,{54,42,30,255}); }
    if(barracks) {
        int px=480+cameraX+(2-7-8)*20,py=85+cameraY+(2+7)*10;
        if(!drawAsset(renderer,14,px,py,false))fill(renderer,px-18,py-24,36,24,{100,95,80,255});
    }
    if(workshop){int px=480+cameraX+(7-8-8)*20,py=85+cameraY+(7+8)*10;fill(renderer,px-20,py-26,40,26,{110,90,65,255});fill(renderer,px-14,py-31,28,8,{75,65,50,255});}
    if(stable){int px=480+cameraX+(5-8-8)*20,py=85+cameraY+(5+8)*10;fill(renderer,px-19,py-25,38,25,{135,105,70,255});fill(renderer,px-7,py-19,14,19,{70,48,30,255});}
    if(archeryRange){int px=480+cameraX+(3-8-8)*20,py=85+cameraY+(3+8)*10;fill(renderer,px-18,py-24,36,24,{135,95,55,255});fill(renderer,px-5,py-20,10,10,{220,190,120,255});}
    if(enemyTownHP>0 && seenAt(enemyTownX,enemyTownY,true)) {
        int px=480+cameraX+(enemyTownX-enemyTownY-8)*20,py=85+cameraY+(enemyTownX+enemyTownY)*10;
        fill(renderer,px-20,py-30,40,30,{145,60,40,255});
        fill(renderer,px-20,py-36,enemyTownHP*40/200,4,{210,80,60,255});
        for(int i=0;i<enemyHouses;++i) fill(renderer,px-45+i*13,py+10,11,12,{150,80,60,255});
        if(enemyBarracks) fill(renderer,px+24,py-20,25,20,{120,55,45,255});
    }
    for(const auto& e:enemies) if(e.hp>0 && seenAt(e.x,e.y,true)) {
        int px=int(480+cameraX+(e.x-e.y-8)*20),py=int(85+cameraY+(e.x+e.y)*10);
        if(!(e.attackTime>0 && drawAsset(renderer,9,px,py,true,e.facing)) && !drawAsset(renderer,e.next<e.route.size()?5:4,px,py,e.next<e.route.size(),e.facing)) fill(renderer,px-5,py-22,10,22,{190,45,40,255});
        fill(renderer,px-10,py-28,e.hp*20/40,3,{210,80,60,255});
    }
    for(auto h:houses) {
        int px=480+cameraX+(h.x-h.y-8)*20,py=85+cameraY+(h.x+h.y)*10;
        if(h.hp<=0){if(!structureBlocked(h.x,h.y))drawAsset(renderer,16,px,py,false);continue;}
        if(h.progress<1.f){auto& stages=spriteSets[15];if(!stages.empty()){auto& f=stages[std::min(stages.size()-1,std::size_t(h.progress*stages.size()))];SDL_Rect dst{px-f.hx,py-f.hy,f.w,f.h};SDL_RenderCopy(renderer,f.texture,nullptr,&dst);}else fill(renderer,px-12,py-8,24,8,{125,98,60,255});fill(renderer,px-12,py-14,int(24*h.progress),4,{220,190,90,255});continue;}
        if(h.hp<100){fill(renderer,px-12,py-29,24,3,{90,40,40,255});fill(renderer,px-12,py-29,24*h.hp/100,3,{65,185,75,255});}
        if(!drawAsset(renderer,6,px,py,false)) {
        fill(renderer,px-10,py-16,20,16,{151,116,73,255});
        fill(renderer,px-12,py-20,24,6,{96,62,37,255}); }
    }
    for(const auto& d:defenses)if(d.hp>0){int px=480+cameraX+(d.x-d.y-8)*20,py=85+cameraY+(d.x+d.y)*10;int h=d.tower?35:13;fill(renderer,px-10,py-h,20,h,{145,145,130,255});fill(renderer,px-12,py-h-5,24,5,{105,105,95,255});fill(renderer,px-10,py-h-10,20*d.hp/(d.tower?150:100),3,{65,185,75,255});}
    for(const auto& d:depots){int px=480+cameraX+(d.x-d.y-8)*20,py=85+cameraY+(d.x+d.y)*10;
        fill(renderer,px-13,py-19,26,19,d.food?Color{160,125,65,255}:Color{115,110,95,255});
        fill(renderer,px-15,py-23,30,5,{95,65,40,255});}
    const Color resourceColors[]={{40,90,30,255},{190,160,40,255},{140,145,150,255},{175,65,55,255}};
    for(const auto& n:nodes) {
        if(n.remaining<=0 || !seenAt(n.x,n.y,true)) continue;
        int px=480+cameraX+(n.x-n.y-8)*20, py=85+cameraY+(n.x+n.y)*10;
        if(n.farm){fill(renderer,px-14,py-8,28,16,{130,94,47,255});for(int row=0;row<4;++row)fill(renderer,px-12,py-7+row*4,24,2,{160,180,65,255});}
        else if(!drawAsset(renderer,17+n.kind,px,py,false))fill(renderer,px-7,py-14,14,14,resourceColors[n.kind]);
    }
    for(std::size_t i=0;i<units.size();++i) {
    const auto& unit=units[i];
    if(unit.hp<=0) continue;
    const int ux=static_cast<int>(480+cameraX+(unit.x-unit.y-8)*20);
    const int uy=static_cast<int>(85+cameraY+(unit.x+unit.y)*10);
    if(unit.selected) fill(renderer,ux-9,uy-3,18,6,{245,220,139,255});
    bool moving=unit.next<unit.route.size();
    int action=-1;
    if(unit.attackTime>0 && unit.soldier)action=8;
    else if(!unit.soldier && !moving && !returning[i] && gatherTarget[i]>=0){
        const auto& n=nodes[gatherTarget[i]];
        if(n.remaining>0 && std::hypot(unit.x-n.x,unit.y-n.y)<0.1f)action=10+n.kind;
    }
    if(unit.siege){fill(renderer,ux-13,uy-12,26,10,{145,100,55,255});fill(renderer,ux-3,uy-28,5,20,{175,135,75,255});fill(renderer,ux-12,uy-5,7,7,{60,50,40,255});fill(renderer,ux+6,uy-5,7,7,{60,50,40,255});}
    else if(unit.cavalry){fill(renderer,ux-12,uy-13,24,12,{135,91,54,255});fill(renderer,ux+8,uy-21,8,13,{135,91,54,255});fill(renderer,ux-4,uy-27,8,16,{65,105,210,255});}
    else if(unit.archer){fill(renderer,ux-5,uy-22,10,22,{85,145,85,255});fill(renderer,ux+6,uy-21,3,18,{170,120,60,255});}
    else if(!(action>=0 && drawAsset(renderer,action,ux,uy,true,unit.facing)) &&
       !drawAsset(renderer,(unit.soldier?2:0)+(moving?1:0),ux,uy,moving,unit.facing)) {
    fill(renderer,ux-5,uy-20,10,18,unit.soldier?Color{110,115,140,255}:Color{42,105,230,255});
    fill(renderer,ux-4,uy-26,8,7,{218,183,137,255}); }
    }
    SDL_RenderSetClipRect(renderer,nullptr);
    if(offscreen){
        SDL_SetRenderTarget(renderer,nullptr);
        SDL_RenderSetClipRect(renderer,&viewport);
        SDL_Rect dst{int(480-480*zoom),int(285-285*zoom),int(kWidth*zoom),int(kHeight*zoom)};
        SDL_RenderCopy(renderer,world,nullptr,&dst);
        SDL_RenderSetClipRect(renderer,nullptr);
    }

    // Minimap uses grid coordinates, independent of the isometric camera.
    fill(renderer,ui::minimap.x,ui::minimap.y,ui::minimap.w,ui::minimap.h,{28,43,49,255});
    constexpr int miniW=170,miniH=100;
    for(int py=0;py<miniH;++py)for(int px=0;px<miniW;++px){
        int mx=px*kColumns/miniW,my=py*kRows/miniH;
        Color c=seenAt(mx,my,false)?tileColor(mx,my):Color{8,10,9,255};
        if(!seenAt(mx,my,true)){c.r/=2;c.g/=2;c.b/=2;}
        fill(renderer,ui::minimap.x+6+px,ui::minimap.y+6+py,1,1,c);
    }
    auto miniDot=[&](float x,float y,Color c){
        int px=std::clamp(int(x*miniW/kColumns),0,miniW-4);
        int py=std::clamp(int(y*miniH/kRows),0,miniH-4);
        fill(renderer,ui::minimap.x+6+px,ui::minimap.y+6+py,4,4,c);
    };
    for(const auto& u:units)if(u.hp>0)miniDot(u.x,u.y,{65,145,255,255});
    for(const auto& e:enemies)if(e.hp>0&&seenAt(e.x,e.y,true))miniDot(e.x,e.y,{230,65,45,255});
    miniDot(townX,townY,{65,145,255,255});
    if(enemyTownHP>0&&seenAt(enemyTownX,enemyTownY,true))miniDot(enemyTownX,enemyTownY,{230,65,45,255});
    drawPrototypeHud(renderer);
}
} // namespace

extern "C" int SDL_main(int, char**) {
    SDL_SetHint(SDL_HINT_RENDER_DRIVER, "opengles2");
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_EVENTS | SDL_INIT_TIMER) != 0) {
        SDL_Log("SDL_Init failed: %s", SDL_GetError());
        return 1;
    }

    SDL_Window* window = SDL_CreateWindow(
        "AOE Android - SDL2 renderer test",
        SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
        kWidth, kHeight,
        SDL_WINDOW_SHOWN | SDL_WINDOW_ALLOW_HIGHDPI);

    if (!window) {
        SDL_Log("SDL_CreateWindow failed: %s", SDL_GetError());
        SDL_Quit();
        return 2;
    }

    SDL_Renderer* renderer = SDL_CreateRenderer(
        window, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
    if (!renderer) {
        SDL_Log("Accelerated renderer unavailable: %s", SDL_GetError());
        renderer = SDL_CreateRenderer(window, -1, SDL_RENDERER_SOFTWARE);
    }
    if (!renderer) {
        SDL_Log("SDL_CreateRenderer failed: %s", SDL_GetError());
        SDL_DestroyWindow(window);
        SDL_Quit();
        return 3;
    }

    SDL_RenderSetLogicalSize(renderer, kWidth, kHeight);
    SDL_RendererInfo rendererInfo{};
    SDL_GetRendererInfo(renderer, &rendererInfo);
    SDL_Log("AOE Android SDL2 prototype started. Renderer: %s",
            rendererInfo.name ? rendererInfo.name : "unknown");

    bool running = true;
    int selectedX = -1;
    int selectedY = -1;
    int taps = 0;
    Uint32 lastTick=SDL_GetTicks();
    SDL_Texture* world=SDL_CreateTexture(renderer,SDL_PIXELFORMAT_RGBA8888,SDL_TEXTUREACCESS_TARGET,kWidth,kHeight);
    // Center the test settlement instead of opening on a remote map edge.
    cameraX=-(townX-townY-8)*20;
    cameraY=ui::viewport.y+ui::viewport.h/2-85-(townX+townY)*10;
    clampCamera();
    bool dragging=false, pointerDown=false, touchActive=false, pinching=false;
    SDL_FingerID secondFinger=0;
    float firstX=0,firstY=0,secondX=0,secondY=0,pinchDistance=0;
    SDL_FingerID finger=0;
    int downX=0,downY=0,lastX=0,lastY=0;
    auto tap=[&](int x,int y){
        if(ui::commandPanel.contains(x,y)){
            const int tab=ui::tabHit(x,y);
            if(tab>=0)commandPage=static_cast<ui::Page>(tab);
            else if(const auto* cmd=ui::actionHit(commandPage,x,y))commandBar(cmd->legacyX,cmd->legacyY);
            return;
        }
        if(matchResult)return;
        if(ui::minimap.contains(x,y)){
            int tx=std::clamp((x-ui::minimap.x-6)*kColumns/170,0,kColumns-1),ty=std::clamp((y-ui::minimap.y-6)*kRows/100,0,kRows-1);
            cameraX=-(tx-ty-8)*20;
            cameraY=200-(tx+ty)*10;
            clampCamera();
            return;
        }
        if(!ui::viewport.contains(x,y))return;
        const float z=world?zoom:1.f;
        const double a=((x-480)/z-cameraX)/20.0+8;
        const double b=((y-285)/z+200-cameraY)/10.0;
        int tx=int(std::lround((a+b)/2)),ty=int(std::lround((b-a)/2));
        if(tx>=0&&tx<kColumns&&ty>=0&&ty<kRows){selectedX=tx;selectedY=ty;++taps;commandTile(tx,ty);}
    };
    auto begin=[&](int x,int y){pointerDown=true;dragging=false;downX=lastX=x;downY=lastY=y;};
    auto motion=[&](int x,int y){
        if(originalExplore&&pointerDown&&downY>=65){exploreX=std::clamp(exploreX+x-lastX,-int(previewMap.width)*20,int(previewMap.height)*20);exploreY=std::clamp(exploreY+y-lastY,-int(previewMap.width+previewMap.height)*10,200);lastX=x;lastY=y;return;}
        if(mapBrowser||!pointerDown||!ui::viewport.contains(downX,downY)||ui::minimap.contains(downX,downY))return;
        if(!dragging && std::hypot(x-downX,y-downY)>12){dragging=true;lastX=downX;lastY=downY;}
        if(dragging){if(!boxSelect)panCamera(int((x-lastX)/(world?zoom:1.f)),int((y-lastY)/(world?zoom:1.f)));lastX=x;lastY=y;}
    };
    auto release=[&](int x,int y){
        if(pointerDown && inventoryOpen){
            auto hit=[&](ui::Rect rect){return rect.contains(downX,downY)&&rect.contains(x,y);};
            if(inventoryPage!=InventoryPage::Files){
                if(hit(inventoryBack)){stopPreviewAudio();inventoryPage=InventoryPage::Files;}
                else if(inventoryPage==InventoryPage::Catalog){
                    if(hit(wavPrev)&&dbIndex>0)--dbIndex;
                    else if(hit(wavNext)&&dbIndex+1<dataInventory.databases.size())++dbIndex;
                }else if(inventoryPage==InventoryPage::Midi){
                    if(hit(wavPlay))playMidiPreview();
                    else if(hit(wavStop))stopPreviewAudio();
                    else if(hit(wavPrev)&&midiIndex>0){stopPreviewAudio();--midiIndex;}
                    else if(hit(wavNext)&&midiIndex+1<dataInventory.previewMidi.size()){stopPreviewAudio();++midiIndex;}
                }else if(inventoryPage==InventoryPage::Scripts&&!dataInventory.scripts.empty()){
                    if(hit(wavPrev)&&scriptIndex>0)--scriptIndex;
                    else if(hit(wavNext)&&scriptIndex+1<dataInventory.scripts.size())++scriptIndex;
                    else if(hit(localWavsButton)&&!dataInventory.scripts.front().per)scriptIndex=0;
                    else if(hit(archiveWavsButton)&&dataInventory.scripts.back().per){
                        const auto& entries=dataInventory.scripts;
                        scriptIndex=std::find_if(entries.begin(),entries.end(),[](const auto& e){return e.per;})-entries.begin();
                    }
                }
            }else if(hit(inventoryBack)){stopPreviewAudio();inventoryOpen=false;}
            else if(hit(catalogButton)&&inventoryReady){stopPreviewAudio();inventoryPage=InventoryPage::Catalog;dbIndex=0;}
            else if(hit(midiButton)&&inventoryReady){stopPreviewAudio();inventoryPage=InventoryPage::Midi;midiIndex=0;}
            else if(hit(scriptButton)&&inventoryReady){stopPreviewAudio();inventoryPage=InventoryPage::Scripts;scriptIndex=0;}
            else if(inventoryReady&&!dataInventory.previewWavs.empty()){
                if(hit(localWavsButton)&&dataInventory.standaloneWavs){stopPreviewAudio();wavIndex=0;}
                else if(hit(archiveWavsButton)&&dataInventory.archiveWavs){stopPreviewAudio();wavIndex=dataInventory.standaloneWavs;}
                else if(hit(wavPlay))playPreviewAudio();
                else if(hit(wavStop))stopPreviewAudio();
                else if(hit(wavPrev)){stopPreviewAudio();if(wavIndex>0)--wavIndex;}
                else if(hit(wavNext)){stopPreviewAudio();if(wavIndex+1<dataInventory.previewWavs.size())++wavIndex;}
            }
            pointerDown=dragging=false;return;
        }
        if(pointerDown && originalExplore){if(y<55&&x>780){originalExplore=false;mapBrowser=true;}pointerDown=dragging=false;return;}
        if(pointerDown && mapBrowser){
            if(inventoryButton.contains(downX,downY)&&inventoryButton.contains(x,y))inventoryOpen=true;
            else if(standaloneJump.contains(downX,downY)&&standaloneJump.contains(x,y)&&dataInventory.standaloneMaps){
                mapIndex=0;loadPreview();
            }else if(campaignJump.contains(downX,downY)&&campaignJump.contains(x,y)&&dataInventory.campaignMaps){
                mapIndex=dataInventory.standaloneMaps;loadPreview();
            }else if(y<55&&x>780)mapBrowser=false;
            else if(y<55&&x>=380&&x<550&&previewMap.width&&previewMap.height){originalExplore=true;mapBrowser=false;exploreX=exploreY=0;}
            else if(y<55&&x>=550&&x<=780)isoPreview=!isoPreview;
            else if(y>490&&!originalScenarios.empty()){if(x<250&&mapIndex>0)--mapIndex;else if(x>710&&mapIndex+1<originalScenarios.size())++mapIndex;loadPreview();}
            pointerDown=dragging=false;return;
        }
        if(pointerDown && ui::mapButton.contains(downX,downY) && ui::mapButton.contains(x,y)){mapBrowser=true;loadPreview();pointerDown=dragging=false;return;}
        if(pointerDown){
            motion(x,y);
            if(dragging && boxSelect){
                int l=std::min(downX,x),r=std::max(downX,x),t=std::min(downY,y),b=std::max(downY,y);
                float z=world?zoom:1.f;activeUnit=-1;int count=0;
                for(std::size_t i=0;i<units.size();++i){
                    auto& u=units[i];
                    float px=480+z*(cameraX+(u.x-u.y-8)*20);
                    float py=285+z*(cameraY+(u.x+u.y)*10-200);
                    u.selected=u.hp>0&&px>=l&&px<=r&&py>=t&&py<=b;
                    if(u.selected){if(activeUnit<0)activeUnit=int(i);++count;}
                }
                groupSelect=count>1;boxSelect=false;
            }else if(!dragging)tap(x,y);
        }
        pointerDown=false;dragging=false;
    };
    while (running) {
        SDL_Event event;
        while(SDL_PollEvent(&event)){
            if(event.type==SDL_QUIT)running=false;
            else if(event.type==SDL_FINGERDOWN && !touchActive){
                touchActive=true;finger=event.tfinger.fingerId;
                firstX=event.tfinger.x*kWidth;firstY=event.tfinger.y*kHeight;
                begin(int(event.tfinger.x*kWidth),int(event.tfinger.y*kHeight));
            }else if(event.type==SDL_FINGERDOWN && touchActive && !pinching && world && event.tfinger.fingerId!=finger){
                secondFinger=event.tfinger.fingerId;secondX=event.tfinger.x*kWidth;secondY=event.tfinger.y*kHeight;
                pinchDistance=std::hypot(firstX-secondX,firstY-secondY);pinching=true;pointerDown=false;
            }else if(event.type==SDL_FINGERMOTION && pinching){
                if(event.tfinger.fingerId==finger){firstX=event.tfinger.x*kWidth;firstY=event.tfinger.y*kHeight;}
                else if(event.tfinger.fingerId==secondFinger){secondX=event.tfinger.x*kWidth;secondY=event.tfinger.y*kHeight;}
                else continue;
                float d=std::hypot(firstX-secondX,firstY-secondY);
                if(d>10 && pinchDistance>10)changeZoom(d/pinchDistance);
                pinchDistance=d;
            }else if(event.type==SDL_FINGERUP && pinching && (event.tfinger.fingerId==finger||event.tfinger.fingerId==secondFinger)){
                pinching=false;pointerDown=false;
                if(event.tfinger.fingerId==finger)finger=secondFinger;
            }else if(event.type==SDL_FINGERMOTION && touchActive && event.tfinger.fingerId==finger){
                firstX=event.tfinger.x*kWidth;firstY=event.tfinger.y*kHeight;
                motion(int(event.tfinger.x*kWidth),int(event.tfinger.y*kHeight));
            }else if(event.type==SDL_FINGERUP && touchActive && event.tfinger.fingerId==finger){
                release(int(event.tfinger.x*kWidth),int(event.tfinger.y*kHeight));touchActive=false;
            }else if(event.type==SDL_MOUSEBUTTONDOWN && event.button.which!=SDL_TOUCH_MOUSEID && !touchActive && event.button.button==SDL_BUTTON_LEFT){
                begin(event.button.x,event.button.y);
            }else if(event.type==SDL_MOUSEMOTION && event.motion.which!=SDL_TOUCH_MOUSEID && !touchActive){
                motion(event.motion.x,event.motion.y);
            }else if(event.type==SDL_MOUSEBUTTONUP && event.button.which!=SDL_TOUCH_MOUSEID && !touchActive && event.button.button==SDL_BUTTON_LEFT){
                release(event.button.x,event.button.y);
            }else if(event.type==SDL_APP_WILLENTERBACKGROUND ||
                     (event.type==SDL_WINDOWEVENT && event.window.event==SDL_WINDOWEVENT_FOCUS_LOST)){
                stopPreviewAudio();
                pointerDown=dragging=touchActive=pinching=false;
            }else if(event.type==SDL_KEYDOWN){
                switch(event.key.keysym.sym){
                    case SDLK_LEFT:panCamera(40,0);break;
                    case SDLK_RIGHT:panCamera(-40,0);break;
                    case SDLK_UP:panCamera(0,40);break;
                    case SDLK_DOWN:panCamera(0,-40);break;
                    case SDLK_HOME:cameraX=cameraY=0;zoom=1.f;break;
                    case SDLK_EQUALS:if(world)changeZoom(1.15f);break;
                    case SDLK_MINUS:if(world)changeZoom(0.87f);break;
                }
            }
        }

        std::string importPath;
        {
            std::lock_guard<std::mutex> lock(g_importMutex);
            if (g_importPending) {
                importPath = g_pendingImportPath;
                g_importPending = false;
            }
        }
        if (!importPath.empty()) {
            loadImportedSprite(renderer, importPath);
            requestInventoryScan(importPath);
            pointerDown=dragging=pinching=false;
        }
        pollInventoryScan();

        // Clear the complete drawable before drawing inside SDL's 16:9 logical
        // viewport. Without this, letterbox regions on taller displays can show
        // uninitialized/stale buffer contents (static noise and repeated strips).
        SDL_SetRenderDrawColor(renderer, 24, 29, 27, 255);
        SDL_RenderClear(renderer);
        const Uint32 now=SDL_GetTicks();
        for(auto& unit:units) if(unit.hp>0 && !matchResult && !mapBrowser && !originalExplore) unit.tick(std::min(0.1f,(now-lastTick)/1000.0f));
        if(!matchResult&&!mapBrowser&&!originalExplore) gatherTick(std::min(0.1f,(now-lastTick)/1000.0f));
        if(!matchResult&&!mapBrowser&&!originalExplore) tickTraining(std::min(0.1f,(now-lastTick)/1000.0f));
        const float dt=std::min(0.1f,(now-lastTick)/1000.0f);
        if(!matchResult&&!mapBrowser&&!originalExplore) {
            tickResearch(dt);
            if(ageTimer>0) {ageTimer-=dt; if(ageTimer<=0) {++age; ageTimer=0;}}
            constructionTick(dt);
            enemyEconomy(dt);
            chaseTargets(dt);
            separateIdleUnits(dt);
            for(auto& e:enemies) if(e.hp>0)e.tick(dt*0.65f);
            combatClock+=dt;
            if(combatClock>=1.0f) {
                combatClock-=1.0f;
                for(const auto& d:defenses)if(d.hp>0&&d.tower){Unit* t=nullptr;float best=5.f;for(auto& e:enemies)if(e.hp>0){float dist=std::hypot(e.x-d.x,e.y-d.y);if(dist<=best){best=dist;t=&e;}}if(t)t->hp=std::max(0,t->hp-5);}
                for(auto& u:units) if(u.hp>0 && u.soldier) {
                    if(u.cooldown>0){u.cooldown-=1;continue;}
                    Unit* target=nullptr;float best=u.range();
                    for(auto& e:enemies) if(e.hp>0 && (u.attackTarget==0 || u.attackTarget==e.enemyId)){float d=std::hypot(u.x-e.x,u.y-e.y);if(d<=best){best=d;target=&e;}}
                    if(target){u.face(target->x,target->y);u.attackTime=0.7f;target->hp=std::max(0,target->hp-u.damage()-techLevel[0]);if(u.siege){u.cooldown=2;for(auto& e:enemies)if(&e!=target&&e.hp>0&&std::hypot(e.x-target->x,e.y-target->y)<=1.5f)e.hp=std::max(0,e.hp-7);}}
                    else if(u.attackTarget<=0 && std::hypot(u.x-enemyTownX,u.y-enemyTownY)<=u.range()){u.face(enemyTownX,enemyTownY);u.attackTime=0.7f;enemyTownHP=std::max(0,enemyTownHP-u.damage()-techLevel[0]-(u.siege?20:0));if(u.siege)u.cooldown=2;}
                }
                for(auto& e:enemies) if(e.hp>0) {
                    int target=-1;float best=1.3f;
                    for(std::size_t i=0;i<units.size();++i) if(units[i].hp>0){float d=std::hypot(units[i].x-e.x,units[i].y-e.y);if(d<=best){best=d;target=int(i);}}
                    HouseSite* house=nullptr;for(auto& h:houses)if(h.hp>0){float d=std::hypot(h.x-e.x,h.y-e.y);if(d<=best){best=d;house=&h;}}
                    Defense* defense=nullptr;for(auto& d:defenses)if(d.hp>0){float dist=std::hypot(e.x-d.x,e.y-d.y);if(dist<=best){best=dist;defense=&d;}}
                    if(townHP>0&&std::hypot(e.x-townX,e.y-townY)<=best){e.face(townX,townY);e.attackTime=0.7f;townHP=std::max(0,townHP-3);}
                    else if(defense){e.face(defense->x,defense->y);e.attackTime=0.7f;defense->hp=std::max(0,defense->hp-3);}
                    else if(house){e.face(house->x,house->y);e.attackTime=0.7f;house->hp=std::max(0,house->hp-3);if(house->hp==0&&house->progress>=1.f)populationLimit=std::max(4,populationLimit-4);}
                    else if(target>=0){auto& u=units[target];e.face(u.x,u.y);e.attackTime=0.7f;u.hp=std::max(0,u.hp-std::max(1,3-(u.soldier?techLevel[1]:0)));if(!u.hp){u.selected=false;if(activeUnit==target)activeUnit=-1;}}
                }
                if(enemyTownHP==0)matchResult=1;
                else if(townHP==0||(livingPopulation()==0 && training<=0))matchResult=-1;
                enemies.erase(std::remove_if(enemies.begin(),enemies.end(),[](const Unit& e){return e.hp<=0;}),enemies.end());
            }
        }
        lastTick=now;
        if(inventoryOpen){
            switch(inventoryPage){
                case InventoryPage::Catalog:drawCatalogScreen(renderer);break;
                case InventoryPage::Midi:drawMidiScreen(renderer);break;
                case InventoryPage::Scripts:drawScriptScreen(renderer);break;
                default:drawInventoryScreen(renderer);break;
            }
        }else if(originalExplore)drawOriginalExplore(renderer);else if(mapBrowser)drawMapBrowser(renderer);else drawScene(renderer, world, selectedX, selectedY, taps);
        if(pointerDown&&dragging&&boxSelect&&!mapBrowser&&!originalExplore){
            SDL_Rect rect{std::min(downX,lastX),std::min(downY,lastY),std::abs(lastX-downX),std::abs(lastY-downY)};
            SDL_Rect clip{ui::viewport.x,ui::viewport.y,ui::viewport.w,ui::viewport.h};SDL_RenderSetClipRect(renderer,&clip);
            SDL_SetRenderDrawColor(renderer,245,220,139,255);SDL_RenderDrawRect(renderer,&rect);SDL_RenderSetClipRect(renderer,nullptr);
        }
        // Diagnostic sprite is not part of the playable map.
        SDL_RenderPresent(renderer);
        SDL_Delay(16);
    }

    stopPreviewAudio();
    if(inventoryJob.valid())inventoryJob.wait();
    if (g_importedSprite) SDL_DestroyTexture(g_importedSprite);
    if (previewTexture) SDL_DestroyTexture(previewTexture);
    for(auto& tiles:g_terrain){for(auto* tex:tiles)SDL_DestroyTexture(tex);tiles.clear();}
    g_importedSprite=nullptr;
    clearSprites();
    if(world)SDL_DestroyTexture(world);
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return 0;
}

extern "C" JNIEXPORT void JNICALL
Java_com_batpham_aoe_MainActivity_nativeGameDataImported(
        JNIEnv* env, jclass, jstring path) {
    if (!path) return;
    const char* chars = env->GetStringUTFChars(path, nullptr);
    if (!chars) return;
    {
        std::lock_guard<std::mutex> lock(g_importMutex);
        g_pendingImportPath.assign(chars);
        g_importPending = true;
    }
    env->ReleaseStringUTFChars(path, chars);
}

#ifdef __ANDROID__
// Java media callbacks may arrive on the UI thread after a stop or reimport.
extern "C" JNIEXPORT void JNICALL
Java_com_batpham_aoe_MainActivity_nativeMidiPreviewState(JNIEnv*,jclass,jlong token,jint state){
    updateMidiState(static_cast<std::int64_t>(token),static_cast<int>(state));
}
#endif
