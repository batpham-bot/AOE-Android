#include <SDL.h>
#include <array>
#include "genie_resources.h"
#include "rts_match.h"
#include "rts_device_test.h"
#include "rts_groups.h"
#include "rts_army_ui.h"
#include "rts_construction_ui.h"
#include "rts_formation.h"
#include "rts_save.h"
#include "rts_campaign.h"
#include "rts_report_ui.h"
#include "rts_session_clock.h"
#include "rts_command_ui.h"
#include "rts_planner_ui.h"
#include "rts_economy_ui.h"
#include "rts_audio.h"
#include "rts_visual.h"
#include <optional>
#include "classic_scenario.h"
#include "prototype_ui.h"
#include "vietnamese_renderer.h"
#include "field_interaction.h"
#include "library_ui.h"
#include "audit_ui.h"
#include "dat_ui.h"
#include "classic_map_audit.h"
#include "terrain_tile.h"
#include "resource_inventory.h"
#include "classic_catalog.h"
#include <future>
#include <chrono>
#include <jni.h>
#include <zlib.h>
#include <cstring>
#include <cstdio>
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
namespace report = aoe::rts::report_ui;
namespace fui = aoe::field_ui;
namespace rts = aoe::rts;
namespace offers = aoe::rts::command_ui;
namespace planner = aoe::rts::planner_ui;
namespace eco = aoe::rts::economy_ui;
namespace army = aoe::rts::army_ui;
namespace construction = aoe::rts::construction_ui;
namespace libui = aoe::library_ui;
ui::Page commandPage=ui::Page::Economy;
std::mutex g_importMutex;
std::string g_pendingImportPath;
bool g_importPending = false,g_revealLibrary=false,g_progressPending=false;
libui::Transfer g_pendingProgress,transfer;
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
// The playable field is independent of imported resources.
rts::Match field;
int boardColumns(){return field.board().columns;}
int boardRows(){return field.board().rows;}
int cameraX=0,cameraY=0;
float zoom=1.f;
fui::Camera camera(bool scaled=true){return {cameraX,cameraY,scaled?zoom:1.f,field.board()};}
void applyCamera(fui::Camera c){c=fui::clamp(c);cameraX=c.x;cameraY=c.y;zoom=c.zoom;}
void changeZoom(float factor){zoom=fui::fitZoom(zoom*factor);}
void clampCamera(){applyCamera(camera());}
void panCamera(int dx,int dy){cameraX+=dx;cameraY+=dy;clampCamera();}

// The playable sandbox uses original, deterministic rules and geometric art.
// Imported data remains a separate read-only inspection path.
std::vector<rts::Id> selection;
rts::ControlGroups squads;
rts::Formation formation=rts::Formation::Compact;
rts::Id selectedBuilding=0,pendingCancelSite=0;int inspectedNode=-1;bool rallyMode=false;
// Explicit player/load pause only. System suspension lives in SessionClock.
bool boxSelect=false,fieldPaused=false,restartPrompt=false,confirmLoad=false,attackMoveMode=false,patrolMode=false,waypointMode=false,escortMode=false,missionMenu=false,guideOpen=false,producerOpen=false,economyOpen=false,armyOpen=false,plannerOpen=false,statsOpen=false;
report::Tab statsTab=report::Tab::Income;
rts::Speed fieldSpeed=rts::Speed::Normal;
planner::View plannerView;
std::string plannerStatus;
eco::Scope economyScope=eco::Scope::Idle;
bool economyAll=false;
std::string economyStatus,armyStatus;
unsigned guidePage=0,producerPage=0,producerJobSlot=0;
rts::Id producerJobId=0;
std::string producerStatus;
rts::Mission pendingMission=rts::Mission::Outpost;
rts::Difficulty pendingDifficulty=rts::Difficulty::Standard;
unsigned pendingMapCode=rts::defaultMapCode;
bool fieldSounds=true,autoSaveEnabled=true;
std::filesystem::path manualSlot,autoSlot,campaignSlot;
rts::campaign::Progress campaignProgress;
bool campaignDirty=false,campaignWritable=false;
std::string campaignStatus;
SDL_AudioDeviceID fieldAudio=0;
Uint32 nextStrikeSound=0;
void stopFieldAudio(){
    if(fieldAudio){SDL_CloseAudioDevice(fieldAudio);fieldAudio=0;}
}
void openPlanner(planner::Tab tab){
    producerOpen=false;plannerOpen=true;plannerView={};plannerView.change(tab);plannerStatus.clear();stopFieldAudio();
}
void openMissionMenu(){
    missionMenu=true;pendingDifficulty=field.difficulty;
    if(field.mission==rts::Mission::Skirmish)pendingMapCode=field.mapCode;
    stopFieldAudio();
}
std::string mapCodeLabel(unsigned code){return "Mã "+std::to_string(1000+code).substr(1);}
void cue(rts::audio::Cue type){
    using namespace rts::audio;
    if(!fieldSounds)return;
    if(combatCue(type)){
        const Uint32 now=SDL_GetTicks();
        if(SDL_TICKS_PASSED(nextStrikeSound,now)&&nextStrikeSound!=now)return;
        nextStrikeSound=now+220;
    }
    if(!fieldAudio){
        if(!(SDL_WasInit(SDL_INIT_AUDIO)&SDL_INIT_AUDIO)&&SDL_InitSubSystem(SDL_INIT_AUDIO)!=0)return;
        SDL_AudioSpec spec{};spec.freq=rate;spec.format=AUDIO_S16SYS;spec.channels=1;spec.samples=512;
        fieldAudio=SDL_OpenAudioDevice(nullptr,0,&spec,nullptr,0);
        if(!fieldAudio)return;
        SDL_PauseAudioDevice(fieldAudio,0);
    }
    if(SDL_GetQueuedAudioSize(fieldAudio)>rate*sizeof(std::int16_t)/2)return;
    auto samples=synthesize(type);
    SDL_QueueAudio(fieldAudio,samples.data(),static_cast<Uint32>(samples.size()*sizeof(std::int16_t)));
}
bool saveField(bool automatic);
bool loadField(bool automatic);
void initSaveSlots();
std::optional<rts::BuildingKind> placing;
std::optional<aoe::Cell> placementSite;
std::string fieldStatus="Chọn công nhân hoặc bộ binh";
bool seenAt(float x,float y,bool current);
void updateVision();
bool knownTile(aoe::Cell p){return seenAt(p.x,p.y,true);}
bool inspectable(int n){return eco::known(field,0,n,knownTile);}
bool selected(rts::Id id){return std::find(selection.begin(),selection.end(),id)!=selection.end();}
void pruneSelection(){
    if(auto* b=field.building(selectedBuilding);!b||b->owner!=0){selectedBuilding=0;rallyMode=false;}
    if(pendingCancelSite!=selectedBuilding||field.cancelConstructionCheck(0,pendingCancelSite)!=rts::Result::Ok)pendingCancelSite=0;
    selection.erase(std::remove_if(selection.begin(),selection.end(),[](auto id){
        const auto* u=field.unit(id);return !u||u->owner!=0;
    }),selection.end());
    if(selection.empty())waypointMode=escortMode=false;
    if(!selection.empty()||selectedBuilding||!inspectable(inspectedNode))inspectedNode=-1;
}
void tell(rts::Result result){fieldStatus=rts::resultText(result);cue(result==rts::Result::Ok?rts::audio::Cue::Accepted:rts::audio::Cue::Rejected);}
std::optional<rts::BuildingKind> buildAction(ui::Action a){
    switch(a){
        case ui::Action::Habitat:return rts::BuildingKind::Habitat;
        case ui::Action::Garden:return rts::BuildingKind::Garden;
        case ui::Action::Depot:return rts::BuildingKind::Depot;
        case ui::Action::Yard:return rts::BuildingKind::Yard;
        case ui::Action::MachineShop:return rts::BuildingKind::MachineShop;
        case ui::Action::Tower:return rts::BuildingKind::Tower;
        case ui::Action::Barrier:return rts::BuildingKind::Barrier;
        case ui::Action::Exchange:return rts::BuildingKind::Exchange;
        case ui::Action::Clinic:return rts::BuildingKind::Clinic;
        default:return {};
    }
}
std::optional<rts::UnitKind> trainAction(ui::Action a){
    switch(a){
        case ui::Action::Crew:return rts::UnitKind::Crew;
        case ui::Action::Guard:return rts::UnitKind::Guard;
        case ui::Action::Ranger:return rts::UnitKind::Ranger;
        case ui::Action::Rover:return rts::UnitKind::Rover;
        case ui::Action::Ram:return rts::UnitKind::Ram;
        default:return {};
    }
}
std::optional<rts::Research> researchAction(ui::Action a){
    switch(a){
        case ui::Action::Tier:return rts::Research::Tier;
        case ui::Action::Power:return rts::Research::Power;
        case ui::Action::Armor:return rts::Research::Armor;
        case ui::Action::Logistics:return rts::Research::Logistics;
        default:return {};
    }
}
std::optional<offers::Offer> commandOffer(ui::Action action){
    if(auto kind=buildAction(action))return offers::construction(field,0,selection,*kind);
    if(auto kind=trainAction(action))return offers::training(field,0,*kind,selectedBuilding);
    if(auto kind=researchAction(action))return planner::researchButton(field,0,*kind);
    if(action==ui::Action::Rally||action==ui::Action::ClearRally)
        return offers::rally(field,0,selectedBuilding,action==ui::Action::ClearRally);
    if(action==ui::Action::CancelQueue)return offers::cancel(field,0,selectedBuilding);
    if(action==ui::Action::SupportBuild){
        const auto r=construction::inspect(field,0,selectedBuilding);
        if(r.result==rts::Result::Ok)return offers::Offer{r.result,"Dân rảnh "+std::to_string(r.idle),"Gọi dân rảnh"};
        if(r.result==rts::Result::Blocked)return offers::Offer{r.result,"Đủ dân hoặc bị chặn","Đã đủ công nhân hoặc vị trí bị chặn"};
        if(r.result==rts::Result::NoSelection)return offers::Offer{r.result,"Hết dân rảnh","Không có công nhân rảnh"};
        if(r.result==rts::Result::NoFunds)return offers::Offer{r.result,"Thiếu gỗ","Cần gỗ để sửa chữa"};
        return offers::Offer{r.result,"Chọn nhà cần xây/sửa","Chọn công trình chưa xong hoặc bị hỏng"};
    }
    if(action==ui::Action::CancelBuild){
        const auto result=field.cancelConstructionCheck(0,selectedBuilding);
        return result==rts::Result::Ok?offers::Offer{result,pendingCancelSite?"Xác nhận lần nữa":"Hoàn phần chưa xây","Hủy xây"}:
            offers::Offer{result,"Chọn nhà đang xây","Chỉ hủy công trình đang xây của bạn"};
    }
    return {};
}
std::string costLabel(const rts::Stock& cost){
    const char* abbrev[]{"G","KL","Đ","TT"};
    std::string out;
    for(unsigned i=0;i<4;++i)if(cost[i]){if(!out.empty())out+=" ";out+=std::to_string(cost[i])+abbrev[i];}
    return out;
}
void focusSelection(){
    float x=0,y=0;unsigned n=0;
    for(auto id:selection)if(const auto* u=field.unit(id)){x+=u->x;y+=u->y;++n;}
    if(n){x/=n;y/=n;cameraX=int(-(x-y-8)*20);cameraY=int(200-(x+y)*10);clampCamera();}
}
void groupCommand(unsigned slot,bool assign){
    pendingCancelSite=0;pruneSelection();
    if(assign){
        fieldStatus=squads.assign(field,0,slot,selection)?"Đội "+std::to_string(slot+1)+" đã lưu":"Chọn đơn vị trước";
    }else{
        auto group=squads.recall(field,0,slot);
        if(group.empty()){fieldStatus="Đội trống";return;}
        selection=std::move(group);selectedBuilding=0;placing.reset();rallyMode=attackMoveMode=patrolMode=waypointMode=escortMode=boxSelect=false;
        focusSelection();fieldStatus="Đội "+std::to_string(slot+1)+" đã chọn";
    }
}
void clearProducerJob(){
    producerJobId=0;producerJobSlot=0;producerStatus.clear();
}
void chooseProducerJob(rts::Id id,unsigned slot){
    clearProducerJob();
    if(field.queueJobCheck(0,id,slot)!=rts::Result::Ok){producerStatus="Ô lệnh trống";return;}
    producerJobId=id;producerJobSlot=slot;
}
void editProducerJob(bool prioritize){
    const auto* b=field.building(producerJobId);
    if(!b||field.queueJobCheck(0,producerJobId,producerJobSlot)!=rts::Result::Ok){
        clearProducerJob();producerStatus="Chọn ô lệnh trước";return;
    }
    const auto kind=b->queue[producerJobSlot];
    const auto result=prioritize?field.prioritizeJob(0,producerJobId,producerJobSlot):field.cancelJob(0,producerJobId,producerJobSlot);
    cue(result==rts::Result::Ok?rts::audio::Cue::Accepted:rts::audio::Cue::Rejected);
    if(result!=rts::Result::Ok){
        producerStatus=prioritize?(producerJobSlot==0?"Không đổi lệnh đang chạy":"Lệnh đã ở vị trí kế tiếp"):"Không thể hủy lệnh";return;
    }
    if(prioritize){
        producerJobSlot=1;
        producerStatus=std::string(rts::spec(kind).name)+" sẽ được huấn luyện kế tiếp";
    }else{
        clearProducerJob();
        producerStatus=std::string("Đã hủy ")+rts::spec(kind).name+" / Hoàn "+costLabel(rts::spec(kind).cost);
    }
    fieldStatus=producerStatus;
}
void focusProducer(rts::Id id){
    if(const auto* b=field.building(id);b&&b->owner==0&&rts::Match::producer(b->kind)){
        selection.clear();selectedBuilding=id;placing.reset();placementSite.reset();
        boxSelect=rallyMode=attackMoveMode=patrolMode=waypointMode=escortMode=false;
        applyCamera(fui::center(camera(),{float(b->cell.x),float(b->cell.y)}));
        commandPage=ui::Page::Train;
        fieldStatus=std::string(rts::spec(b->kind).name)+" đã chọn";
        producerOpen=false;
    }
}
void clearFieldSelection(){
    selection.clear();selectedBuilding=0;pendingCancelSite=0;inspectedNode=-1;
    placing.reset();placementSite.reset();
    boxSelect=rallyMode=attackMoveMode=patrolMode=waypointMode=escortMode=false;
}
void selectIdleWorkers(){
    auto ids=eco::workers(field,0,eco::Scope::Idle,{});
    if(ids.empty()){economyStatus="Không có công nhân rảnh";return;}
    clearFieldSelection();selection=std::move(ids);economyOpen=false;
    focusSelection();fieldStatus="Đã chọn "+std::to_string(selection.size())+" công nhân rảnh";
}
void assignEconomy(unsigned kind){
    updateVision();
    const auto report=eco::assign(field,0,economyScope,selection,kind,knownTile,economyAll?60:1);
    if(!report.eligible)economyStatus=economyScope==eco::Scope::Idle?"Không có công nhân rảnh":"Chưa chọn công nhân";
    else if(!report.sites)economyStatus="Không có nguồn tài nguyên đang nhìn thấy";
    else if(!report.assigned)economyStatus="Không tìm được đường đến nguồn tài nguyên";
    else economyStatus="Đã phân công "+std::to_string(report.assigned)+"/"+std::to_string(report.eligible)+" công nhân: "+eco::resourceNames[kind];
    if(report.assigned){
        placing.reset();placementSite.reset();boxSelect=rallyMode=attackMoveMode=patrolMode=waypointMode=escortMode=false;
    }
    fieldStatus=economyStatus;cue(report.assigned?rts::audio::Cue::Accepted:rts::audio::Cue::Rejected);
}
void selectArmy(std::vector<rts::Id> ids){
    if(ids.empty()){armyStatus="Không có đơn vị phù hợp";return;}
    clearFieldSelection();selection=std::move(ids);
    focusSelection();armyStatus="Đã chọn "+std::to_string(selection.size())+" đơn vị";
    fieldStatus=armyStatus;
}
void changeStance(rts::Stance stance){
    const auto n=army::applyStance(field,0,selection,stance);
    armyStatus=n?std::string(rts::stanceName(stance))+" / "+std::to_string(n)+" đơn vị":"Chọn quân chiến đấu trước";
    fieldStatus=armyStatus;cue(n?rts::audio::Cue::Accepted:rts::audio::Cue::Rejected);
}
void commandAction(ui::Action action){
    pruneSelection();
    if(action!=ui::Action::CancelBuild)pendingCancelSite=0;
    if(action==ui::Action::Guide){guideOpen=true;guidePage=0;stopFieldAudio();return;}
    if(action==ui::Action::Missions){openMissionMenu();return;}
    if(action==ui::Action::Restart||action==ui::Action::Load){
        pendingMission=field.mission;pendingDifficulty=field.difficulty;pendingMapCode=field.mapCode;confirmLoad=action==ui::Action::Load;restartPrompt=true;return;
    }
    if(action==ui::Action::Save){
        const bool ok=saveField(false);
        fieldStatus=ok?"Đã lưu trận":"Lưu trận thất bại";
        if(ok){autoSaveEnabled=true;saveField(true);}
        cue(ok?rts::audio::Cue::Completed:rts::audio::Cue::Rejected);return;
    }
    if(action==ui::Action::Sound){
        fieldSounds=!fieldSounds;
        if(!fieldSounds)stopFieldAudio();else cue(rts::audio::Cue::Accepted);
        fieldStatus=fieldSounds?"Bật âm thanh":"Tắt âm thanh";saveField(true);return;
    }
    if(action==ui::Action::Statistics){statsOpen=true;statsTab=report::Tab::Income;stopFieldAudio();return;}
    if(field.result)return;
    if(action==ui::Action::Speed){
        fieldSpeed=rts::nextSpeed(fieldSpeed);
        fieldStatus=std::string("Tốc độ ")+rts::speedName(fieldSpeed);
        saveField(true);return;
    }
    if(action==ui::Action::ResearchManager){openPlanner(planner::Tab::Research);return;}
    if(action==ui::Action::TradeManager){openPlanner(planner::Tab::Trade);return;}
    if(action==ui::Action::ArmyManager){armyOpen=true;armyStatus.clear();stopFieldAudio();return;}
    if(action==ui::Action::EconomyManager){
        economyOpen=true;economyScope=eco::Scope::Idle;economyAll=false;economyStatus.clear();stopFieldAudio();return;
    }
    if(action==ui::Action::Formation){
        formation=rts::nextFormation(formation);
        fieldStatus=std::string("Đội hình: ")+rts::formationName(formation);return;
    }
    if(action==ui::Action::ClearSelection){
        clearFieldSelection();fieldStatus="Đã bỏ chọn";return;
    }
    if(action==ui::Action::Producers){
        producerOpen=true;producerPage=0;clearProducerJob();stopFieldAudio();return;
    }
    inspectedNode=-1;
    // An active placement can always be canceled, even if resources changed
    // since opening it. Failed offers do not change selection or target modes.
    if(auto kind=buildAction(action);kind&&placing&&*placing==*kind){
        placing.reset();placementSite.reset();fieldStatus="Đã hủy xây dựng";return;
    }
    const auto offered=commandOffer(action);
    if(offered&&offered->result!=rts::Result::Ok){
        fieldStatus=offered->explanation;cue(rts::audio::Cue::Rejected);return;
    }
    if(action==ui::Action::SupportBuild){
        const auto r=construction::sendIdle(field,0,selectedBuilding);
        tell(r.result);
        if(r.sent)fieldStatus="Đã gọi "+std::to_string(r.sent)+" công nhân";
        return;
    }
    if(action==ui::Action::CancelBuild){
        const auto refund=costLabel(field.constructionRefund(0,selectedBuilding));
        if(pendingCancelSite!=selectedBuilding){
            pendingCancelSite=selectedBuilding;
            fieldStatus="Bấm Xác nhận hủy lần nữa / Hoàn "+(refund.empty()?std::string("0"):refund);
            return;
        }
        const auto result=field.cancelConstruction(0,selectedBuilding);pendingCancelSite=0;tell(result);
        if(result==rts::Result::Ok){selectedBuilding=0;fieldStatus="Đã hủy xây / Hoàn "+(refund.empty()?std::string("0"):refund);}
        return;
    }
    if(action>=ui::Action::Set1&&action<=ui::Action::Recall3){
        const auto index=static_cast<unsigned>(action)-static_cast<unsigned>(ui::Action::Set1);
        groupCommand(index/2,index%2==0);return;
    }
    if(action==ui::Action::IdleCrew){
        const auto id=rts::nextIdleCrew(field,0,selection.size()==1?selection.front():0);
        if(id){selection={id};selectedBuilding=0;placing.reset();rallyMode=attackMoveMode=patrolMode=waypointMode=escortMode=boxSelect=false;focusSelection();fieldStatus="Đã chọn công nhân rảnh";}
        else fieldStatus="Không có công nhân rảnh";
        return;
    }
    if(action==ui::Action::Pause){fieldPaused=!fieldPaused;fieldStatus=fieldPaused?"Đã tạm dừng":"Đã tiếp tục";if(fieldPaused)stopFieldAudio();return;}
    if(action!=ui::Action::AttackMove&&action!=ui::Action::Waypoint)attackMoveMode=false;
    if(action!=ui::Action::Patrol)patrolMode=false;
    if(action!=ui::Action::Rally)rallyMode=false;
    if(action!=ui::Action::Waypoint&&action!=ui::Action::AttackMove)waypointMode=false;
    if(action!=ui::Action::Escort)escortMode=false;
    if(action==ui::Action::Rally){
        rallyMode=!rallyMode;placing.reset();boxSelect=false;
        fieldStatus=rallyMode?offered->explanation:"Đã tắt chọn điểm tập kết";return;
    }
    if(action==ui::Action::ClearRally){
        const auto result=field.clearRally(0,selectedBuilding);tell(result);
        if(result==rts::Result::Ok)fieldStatus="Đã bỏ điểm tập kết";
        return;
    }
    if(action==ui::Action::CancelQueue){tell(field.cancelLast(0,selectedBuilding));return;}
    if(auto kind=buildAction(action)){
        placementSite.reset();
        placing=kind;boxSelect=false;fieldStatus=std::string("Chọn đất xây ")+rts::spec(*kind).name;
        return;
    }
    placing.reset();
    if(auto kind=trainAction(action)){
        const auto result=field.queueUnit(0,*kind,selectedBuilding);tell(result);
        if(result==rts::Result::Ok&&offered)fieldStatus=offered->explanation;
        return;
    }
    if(auto kind=researchAction(action)){
        const auto result=field.queueResearch(0,*kind);tell(result);
        if(result==rts::Result::Ok&&offered)fieldStatus=offered->explanation;
        return;
    }
    switch(action){
        case ui::Action::Escort:
            if(army::selectedCombat(field,0,selection).empty()){
                fieldStatus="Chọn quân chiến đấu để hộ tống";escortMode=false;break;
            }
            boxSelect=false;
            escortMode=!escortMode;
            fieldStatus=escortMode?"Chạm đơn vị đồng minh để hộ tống":"Đã tắt chọn hộ tống";
            break;
        case ui::Action::Waypoint:
            if(selection.empty()){tell(rts::Result::NoSelection);break;}
            boxSelect=false;
            waypointMode=!waypointMode;
            fieldStatus=waypointMode?"Chạm các điểm đến theo thứ tự":"Đã tắt xếp điểm";
            break;
        case ui::Action::Patrol:
        case ui::Action::AttackMove:
            if(!std::any_of(selection.begin(),selection.end(),[](auto id){auto* u=field.unit(id);return u&&u->kind!=rts::UnitKind::Crew;})){
                fieldStatus="Chọn quân chiến đấu";attackMoveMode=patrolMode=false;break;
            }
            boxSelect=false;
            if(action==ui::Action::Patrol){
                patrolMode=!patrolMode;
                fieldStatus=patrolMode?"Chạm điểm tuần tra":"Đã tắt tuần tra";
            }else{
                attackMoveMode=!attackMoveMode;
                fieldStatus=attackMoveMode?"Chạm đích để vừa đi vừa đánh":"Đã tắt vừa đi vừa đánh";
            }
            break;
        case ui::Action::AllCrew:case ui::Action::AllGuards:
            selection.clear();selectedBuilding=0;
            for(auto& u:field.units)if(u.owner==0&&u.hp>0&&((u.kind==rts::UnitKind::Crew)==(action==ui::Action::AllCrew)))selection.push_back(u.id);
            fieldStatus=selection.empty()?"Không có đơn vị phù hợp":"Đã chọn nhóm";break;
        case ui::Action::Box:selectedBuilding=0;boxSelect=!boxSelect;fieldStatus=boxSelect?"Kéo để chọn":"Đã tắt chọn vùng";break;
        case ui::Action::Stop:
            for(auto id:selection)field.stop(id);
            fieldStatus=selection.empty()?"Chọn một đơn vị":"Đã dừng các đơn vị";break;
        case ui::Action::Return:{
            bool ok=false;
            for(auto id:selection)ok|=field.deliver(id)==rts::Result::Ok;
            fieldStatus=ok?"Đang chuyển hàng":"Không có hàng hoặc kho";break;
        }
        default:break;
    }
}
void confirmPlacement(){
    if(!placing||field.result)return;
    if(!placementSite){fieldStatus="Chạm đất trước";return;}
    pruneSelection();
    const auto site=*placementSite;
    if(!fui::placementReady(field,selection,*placing,site,seenAt(site.x,site.y,true))){
        fieldStatus=fui::placementMessage(field,selection,*placing,site,seenAt(site.x,site.y,true));
        cue(rts::audio::Cue::Rejected);return;
    }
    auto result=rts::Result::NoSelection;
    for(auto id:selection){
        auto* u=field.unit(id);if(!u||u->kind!=rts::UnitKind::Crew)continue;
        result=field.construct(id,*placing,site);
        if(result==rts::Result::Ok){
            const auto* b=field.buildingAt(site);
            if(b)for(auto other:selection)if(other!=id)field.workAt(other,b->id);
            placing.reset();placementSite.reset();break;
        }
    }
    tell(result);
}
void cancelPlacement(){placing.reset();placementSite.reset();fieldStatus="Đã hủy xây dựng";}
rts::Result fieldGroupMove(aoe::Cell to,bool engage=false,bool repeating=false,bool append=false){
    rts::FormationReport report;
    if(selection.size()==1){
        report.result=repeating?field.patrol(selection.front(),to):field.move(selection.front(),to,engage,append);
    }else if(formation==rts::Formation::Compact){
        report.result=field.moveGroup(selection,to,engage,repeating,append);
    }else report=rts::moveFormation(field,0,selection,to,formation,engage,repeating,append);
    tell(report.result);
    if(append){
        if(report.result==rts::Result::Ok)fieldStatus=report.assigned?
            "Đã xếp điểm cho "+std::to_string(report.assigned)+"/"+std::to_string(report.eligible)+" đơn vị":"Đã xếp điểm";
        else if(report.result==rts::Result::Invalid)fieldStatus="Chọn đơn vị rảnh hoặc đang di chuyển";
    }else if(report.assigned){
        fieldStatus=std::string(rts::formationName(formation))+" - "+std::to_string(report.assigned)+"/"+std::to_string(report.eligible)+" đã nhận lệnh";
    }
    return report.result;
}
void commandTile(int x,int y,rts::Id hitId=0,bool append=false){
    if(field.result)return;
    pruneSelection();inspectedNode=-1;pendingCancelSite=0;
    const aoe::Cell to{x,y};
    if(escortMode){
        if(!hitId)for(const auto& u:field.units){
            if(u.owner==0&&u.hp>0&&rts::same(field.cell(u),to)){hitId=u.id;break;}
        }
        unsigned count=0;
        for(const auto id:army::selectedCombat(field,0,selection))
            if(field.escort(0,id,hitId)==rts::Result::Ok)++count;
        tell(count?rts::Result::Ok:rts::Result::Invalid);
        if(count){
            fieldStatus=std::to_string(count)+" đơn vị đang hộ tống";
            escortMode=false;
        }else fieldStatus="Chọn đơn vị đồng minh khác để hộ tống";
        return;
    }
    if(rallyMode){
        if(!seenAt(x,y,false)){fieldStatus="Khám phá điểm tập kết trước";return;}
        const int node=seenAt(x,y,true)?field.nodeAt(to):-1;
        const auto result=node>=0?field.setResourceRally(0,selectedBuilding,node):field.setRally(0,selectedBuilding,to);
        tell(result);
        if(result==rts::Result::Ok){
            rallyMode=false;
            if(node>=0)fieldStatus=std::string("Công nhân mới sẽ thu thập ")+eco::resourceNames[field.nodes[node].kind];
        }else if(node>=0&&result==rts::Result::Invalid){
            fieldStatus="Chọn căn cứ và nguồn tài nguyên có thể thu thập";
        }
        return;
    }
    if(patrolMode){
        if(selection.empty()){tell(rts::Result::NoSelection);return;}
        const auto result=fieldGroupMove(to,true,true);
        if(result==rts::Result::Ok)patrolMode=false;
        return;
    }
    if(attackMoveMode||append){
        if(selection.empty()){tell(rts::Result::NoSelection);return;}
        const auto result=fieldGroupMove(to,attackMoveMode,false,append);
        if(result==rts::Result::Ok)attackMoveMode=false;
        return;
    }
    if(placing){
        placementSite=to;
        fieldStatus=fui::placementMessage(field,selection,*placing,to,seenAt(x,y,true));
        return;
    }
    if(boxSelect){fieldStatus="Kéo khung quanh các đơn vị";return;}
    for(auto& u:field.units)if(u.owner==0&&u.hp>0&&(hitId?u.id==hitId:rts::distance(u.x,u.y,float(x),float(y))<0.72f)){
        selection={u.id};selectedBuilding=0;fieldStatus=rts::spec(u.kind).name;return;
    }
    if(const auto* b=field.buildingAt(to);b&&b->owner==0&&selection.empty()){
        selectedBuilding=b->id;fieldStatus=rts::spec(b->kind).name;
        if(rts::Match::producer(b->kind))commandPage=ui::Page::Train;
        return;
    }
    if(selection.empty()){
        selectedBuilding=0;
        const int n=field.nodeAt(to);
        if(inspectable(n)){
            inspectedNode=n;
            fieldStatus=std::string(eco::resourceNames[field.nodes[n].kind])+" - Chọn công nhân để thu thập";
        }else fieldStatus="Chọn đơn vị trước";
        return;
    }
    rts::Id enemy=0;
    if(seenAt(x,y,true)){
        for(auto& u:field.units)if(u.owner==1&&u.hp>0&&(hitId?u.id==hitId:rts::distance(u.x,u.y,float(x),float(y))<0.8f)){enemy=u.id;break;}
        if(!enemy)if(auto* b=field.buildingAt(to);b&&b->owner==1&&(!hitId||b->id==hitId))enemy=b->id;
    }
    if(enemy){
        bool ok=false;for(auto id:selection)ok|=field.attack(id,enemy,true)==rts::Result::Ok;
        tell(ok?rts::Result::Ok:rts::Result::Invalid);return;
    }
    if(auto* b=field.buildingAt(to);b&&b->owner==0){
        bool ok=false;
        const auto target=b->id;
        if(rts::Match::dropSite(*b,0)){
            const auto delivery=eco::deliverSelectedTo(field,0,selection,target);
            if(delivery.eligible){
                tell(delivery.result);
                if(delivery.assigned)fieldStatus="Chuyển hàng đến "+std::string(rts::spec(b->kind).name)+" - "+std::to_string(delivery.assigned)+"/"+std::to_string(delivery.eligible);
                return;
            }
        }
        const bool repair=!b->complete()||b->hp<rts::spec(b->kind).hp;
        if(repair){
            for(auto id:selection)ok|=field.workAt(id,target)==rts::Result::Ok;
            if(ok){tell(rts::Result::Ok);return;}
        }
        if(b->kind!=rts::BuildingKind::Garden||field.nodeAt(to)<0){
            selection.clear();selectedBuilding=b->id;fieldStatus=rts::spec(b->kind).name;
            if(rts::Match::producer(b->kind))commandPage=ui::Page::Train;
            return;
        }
    }
    const auto n=field.nodeAt(to);
    if(n>=0&&seenAt(x,y,true)){
        bool ok=false;for(auto id:selection)ok|=field.gather(id,n)==rts::Result::Ok;
        tell(ok?rts::Result::Ok:rts::Result::Invalid);return;
    }
    fieldGroupMove(to);
}

struct Color {
    Uint8 r, g, b, a;
};

Color tileColor(int x,int y) {
    const auto c=rts::visual::terrainColor(field.mission,x,y,field.mapCode);return {c.r,c.g,c.b,c.a};
}
SDL_Color sdlColor(Color c){return {c.r,c.g,c.b,c.a};}
SDL_Point fieldScreen(float x,float y){
    const auto q=fui::world(camera(false),x,y);return {int(q.x),int(q.y)};
}
struct FieldHit {aoe::Cell cell{};rts::Id id=0;float depth=-1;};
std::optional<FieldHit> fieldObjectHit(float px,float py){
    FieldHit best;
    auto consider=[&](float x,float y,int half,int height,rts::Id id,int layer){
        auto p=fieldScreen(x,y);
        if(px<p.x-half||px>p.x+half||py<p.y-height||py>p.y+5)return;
        const float d=x+y+layer*.001f;
        if(d>=best.depth)best={{int(std::lround(x)),int(std::lround(y))},id,d};
    };
    for(std::size_t i=0;i<field.nodes.size();++i){
        const auto& n=field.nodes[i];
        if(field.available(int(i))&&!n.garden&&seenAt(n.cell.x,n.cell.y,true))
            consider(n.cell.x,n.cell.y,rts::visual::nodeHalf(n.kind),rts::visual::nodeHeight(n.kind),0,0);
    }
    for(auto& b:field.buildings)if(b.hp>0&&(b.owner==0||seenAt(b.cell.x,b.cell.y,true)))
        consider(b.cell.x,b.cell.y,rts::visual::buildingHalf(b.kind),b.complete()?rts::visual::buildingHeight(b.kind):32,b.id,1);
    for(auto& u:field.units)if(u.hp>0&&(u.owner==0||seenAt(u.x,u.y,true)))
        consider(u.x,u.y,rts::visual::unitHalf(u.kind),rts::visual::unitHeight(u.kind),u.id,2);
    if(best.depth>=0)return best;
    return {};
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
namespace audit = aoe::audit_ui;
namespace dui = aoe::dat_ui;
namespace cdb = aoe::classic_db;
std::vector<inventory::ScenarioEntry> originalScenarios;
bool mapBrowser=false, originalExplore=false, inventoryOpen=false;
enum class InventoryPage { Files, Catalog, Midi, Scripts, FileAudit, References, Maps, Database, MapCoverage };
InventoryPage inventoryPage=InventoryPage::Files;
int exploreX=0,exploreY=0;
size_t mapIndex=0;
aoe::scenario::Map previewMap;
SDL_Texture* previewTexture=nullptr;
bool previewTextureDirty=true;
inventory::Inventory dataInventory;
std::future<inventory::Inventory> inventoryJob;
std::string pendingInventoryRoot,storedRoot,pendingResourceRoot;
bool inventoryReady=false,inventoryScanning=false,inventoryFailed=false;
std::size_t wavIndex=0,dbIndex=0,midiIndex=0,scriptIndex=0;
std::size_t auditPage=0;
unsigned auditFilter=0;
std::vector<std::size_t> auditRows;
dui::State datView;
std::size_t compareIndex=audit::noIndex,coveragePage=0;
aoe::classic_map_audit::Coverage mapCoverage;
const cdb::Database* activeDatabase(){
    if(dbIndex>=dataInventory.databases.size())return nullptr;
    const auto& d=dataInventory.databases[dbIndex].database;
    return d?&*d:nullptr;
}
std::size_t adjacentDatabase(std::size_t start,int direction){
    const auto& dbs=dataInventory.databases;
    if(direction>0){
        for(std::size_t i=start==audit::noIndex?0:start+1;i<dbs.size();++i)if(dbs[i].database)return i;
    }else if(start<dbs.size()){
        for(std::size_t i=start;i>0;--i)if(dbs[i-1].database)return i-1;
    }
    return audit::noIndex;
}
void setCoverage(std::size_t index){
    if(index>=dataInventory.databases.size()||!dataInventory.databases[index].database)return;
    compareIndex=index;coveragePage=0;
    mapCoverage=aoe::classic_map_audit::compare(previewMap,*dataInventory.databases[index].database);
}
std::size_t databaseRows(const cdb::Database& db){
    switch(datView.tab){
        case dui::Tab::Terrain:return db.terrains.size();
        case dui::Tab::Civs:return db.civs.size();
        case dui::Tab::Units:return datView.civ<db.civs.size()?db.civs[datView.civ].units.size():0;
        case dui::Tab::Techs:return db.techs.size();
        case dui::Tab::Effects:return db.effects.size();
        default:return 0;
    }
}
std::size_t databaseDetailRows(const cdb::Database& db){
    if(datView.detail>=databaseRows(db))return 0;
    if(datView.tab==dui::Tab::Units){
        const auto& u=db.civs[datView.civ].units[datView.detail];
        return u.attacks.size()+u.armors.size();
    }
    if(datView.tab==dui::Tab::Effects)return db.effects[datView.detail].commands.size();
    return 0;
}

void openAudit(InventoryPage page,unsigned filter=0){
    inventoryPage=page;auditPage=0;auditFilter=filter;auditRows.clear();
    if(page==InventoryPage::FileAudit)auditRows=audit::fileRows(dataInventory.files,static_cast<audit::FileFilter>(filter));
    else if(page==InventoryPage::Maps)auditRows=audit::mapRows(originalScenarios,static_cast<audit::MapFilter>(filter));
    else if(page==InventoryPage::References&&dbIndex<dataInventory.databases.size())
        auditRows=audit::refRows(dataInventory.databases[dbIndex].references,static_cast<audit::RefFilter>(filter));
}
bool pagedAudit(){return inventoryPage==InventoryPage::FileAudit||inventoryPage==InventoryPage::References||inventoryPage==InventoryPage::Maps;}
unsigned filterCount(){
    if(inventoryPage==InventoryPage::FileAudit)return audit::fileNames.size();
    if(inventoryPage==InventoryPage::References)return audit::refNames.size();
    return audit::mapNames.size();
}
SDL_AudioDeviceID previewAudio=0;
const char* audioStatus="Đã dừng";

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
    constexpr const char* labels[]{"Đã dừng","Đang chuẩn bị","Đang phát","Đã kết thúc","Phát thất bại"};
    return labels[midiState];
}
void openImporter(){
#ifdef __ANDROID__
    auto* env=static_cast<JNIEnv*>(SDL_AndroidGetJNIEnv());
    if(!env)return;
    auto activity=static_cast<jobject>(SDL_AndroidGetActivity());
    if(!activity)return;
    const auto klass=env->GetObjectClass(activity);
    if(klass&&!env->ExceptionCheck()){
        const auto method=env->GetMethodID(klass,"requestDataImport","()V");
        if(method&&!env->ExceptionCheck())env->CallVoidMethod(activity,method);
    }
    if(env->ExceptionCheck())env->ExceptionClear();
    if(klass)env->DeleteLocalRef(klass);
    env->DeleteLocalRef(activity);
#endif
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
    audioStatus="Đã dừng";
}
void playPreviewAudio(){
    stopPreviewAudio();
    if(!inventoryReady||wavIndex>=dataInventory.previewWavs.size())return;
    inventory::Bytes bytes;
    if(!inventory::readPreviewWav(dataInventory.previewWavs[wavIndex],bytes)){
        audioStatus="Tệp đã thay đổi";return;
    }
    if(!(SDL_WasInit(SDL_INIT_AUDIO)&SDL_INIT_AUDIO)&&SDL_InitSubSystem(SDL_INIT_AUDIO)!=0){audioStatus="Không có âm thanh";return;}
    SDL_AudioSpec spec{};
    Uint8* buffer=nullptr;Uint32 length=0;
    SDL_RWops* rw=SDL_RWFromConstMem(bytes.data(),static_cast<int>(bytes.size()));
    if(!rw||!SDL_LoadWAV_RW(rw,1,&spec,&buffer,&length)){
        audioStatus="Lỗi đọc WAV";return;
    }
    spec.callback=nullptr;spec.userdata=nullptr;
    previewAudio=SDL_OpenAudioDevice(nullptr,0,&spec,nullptr,0);
    if(!previewAudio||SDL_QueueAudio(previewAudio,buffer,length)!=0){
        SDL_FreeWAV(buffer);stopPreviewAudio();audioStatus="Lỗi phát âm thanh";return;
    }
    SDL_FreeWAV(buffer);
    SDL_PauseAudioDevice(previewAudio,0);
    audioStatus="Đang phát";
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
    storedRoot=root;pendingInventoryRoot=root;pendingResourceRoot=root;inventoryReady=false;inventoryFailed=false;inventoryScanning=!root.empty();
    originalScenarios.clear();mapIndex=0;previewMap={};previewTextureDirty=true;
    dataInventory={};originalExplore=false;auditRows.clear();auditPage=auditFilter=0;
}
void pollInventoryScan(){
    if(inventoryJob.valid()&&inventoryJob.wait_for(std::chrono::seconds(0))==std::future_status::ready){
        try{
            auto result=inventoryJob.get();
            if(pendingInventoryRoot.empty()&&!transfer.busy()&&!storedRoot.empty()){
                dataInventory=std::move(result);
                originalScenarios=std::move(dataInventory.maps);
                inventoryReady=true;inventoryScanning=false;
                loadPreview();
                SDL_Log("Map previews available: %zu",originalScenarios.size());
            }else if(pendingInventoryRoot.empty()&&!storedRoot.empty()){
                pendingInventoryRoot=storedRoot;
            }
        }catch(...){
            if(pendingInventoryRoot.empty()){
                if(transfer.busy()&&!storedRoot.empty())pendingInventoryRoot=storedRoot;
                else{inventoryFailed=!storedRoot.empty();inventoryScanning=false;}
            }
        }
    }
    if(!inventoryJob.valid()&&!pendingInventoryRoot.empty()&&!transfer.busy()&&(mapBrowser||inventoryOpen)){
        auto root=std::move(pendingInventoryRoot);pendingInventoryRoot.clear();
        try{inventoryJob=std::async(std::launch::async,[root]{return inventory::scan(root);});}
        catch(...){inventoryFailed=true;inventoryScanning=false;}
    }
    if(previewAudio&&SDL_GetQueuedAudioSize(previewAudio)==0)audioStatus="Đã kết thúc";
}

using DatGraphic=aoe::catalog::Graphic;
std::vector<DatGraphic> datGraphics;

// Runtime counters describe the latest resource-loading attempt, not gameplay readiness.
struct ResourceDiagnostics {
    const char* status = "Chưa có đường dẫn";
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
    clearSprites();
    for(auto& tiles:g_terrain){for(auto* tex:tiles)SDL_DestroyTexture(tex);tiles.clear();}
    resourceDiagnostics = {};
    resourceDiagnostics.status = "Bắt đầu nhập";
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
        resourceDiagnostics.status = "Thiếu tệp lưu trữ";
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
        resourceDiagnostics.status = "Bảng màu lỗi";
        SDL_Log("AOE palette lookup or parse failed: %s", error.c_str());
        return false;
    }
    SDL_Log("AOE archive layers: graphics=%zu interface=%zu expansion=%s",
            graphicsLayers.size(), interfaceLayers.size(), preferExpansion ? "yes" : "no");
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
        && resourceDiagnostics.flatTerrainFrames ? "Đã giải mã mẫu" : "Kiểm tra một phần";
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

// Embedded UTF-8 font; widths and clipping use glyphs, not byte counts.
aoe::vi::Font hudFont;
void hudText(SDL_Renderer* r,int x,int y,const std::string& value,int scale=2,int available=-1){
    if(available<0)available=kWidth-x-8;
    hudFont.draw(r,x,y,value,aoe::vi::fit(value,scale,available),available);
}
void centeredText(SDL_Renderer* r,ui::Rect rect,const std::string& label,int preferred=3){
    while(preferred>1&&aoe::vi::height(preferred)>rect.h+2)--preferred;
    const int available=std::max(0,rect.w-10);
    const int size=aoe::vi::fit(label,preferred,available);
    const int width=std::min(available,aoe::vi::width(label,size));
    hudText(r,rect.x+std::max(5,(rect.w-width)/2),
            rect.y+(rect.h-aoe::vi::height(size))/2,label,size,available);
}
// Keep this panel separate from the map preview and avoid showing resource IDs.
void drawResourceDiagnostics(SDL_Renderer* r) {
    const auto& d = resourceDiagnostics;
    constexpr int x = 710;
    hudText(r,x,142,"Kiểm tra tài nguyên");
    hudText(r,x,163,d.status);
    hudText(r,x,184,"Đồ họa DAT "+std::to_string(d.datGraphics));
    hudText(r,x,206,"DRS đồ họa "+std::to_string(d.graphicsLayers));
    hudText(r,x,228,"DRS giao diện "+std::to_string(d.interfaceLayers));
    hudText(r,x,250,"Bảng màu "+std::to_string(d.paletteColors));
    hudText(r,x,272,"Nhóm hình "+std::to_string(d.spriteRoles)+"/"+std::to_string(spriteSets.size()));
    hudText(r,x,294,"Khung hình "+std::to_string(d.spriteFrames));
    hudText(r,x,316,"Ô đất phẳng "+std::to_string(d.flatTerrainFrames));
    hudText(r,x,338,"Hình dạng khác "+std::to_string(d.otherTerrainShapes));
    hudText(r,x,360,"Kịch bản "+std::to_string(originalScenarios.size()));
    hudText(r,x,400,"Chỉ xem trước");
    for(const auto& set:spriteSets)if(!set.empty()){
        const auto& f=set.front();
        const float scale=std::min({1.f,100.f/f.w,68.f/f.h});
        const int w=std::max(1,int(f.w*scale)),h=std::max(1,int(f.h*scale));
        SDL_Rect dst{x+(220-w)/2,420+(68-h)/2,w,h};
        SDL_RenderCopy(r,f.texture,nullptr,&dst);
        break;
    }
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
constexpr auto inventoryButton=libui::filesButton;
constexpr auto importButton=libui::importButton;
constexpr ui::Rect inventoryBack{780,7,166,38};
constexpr ui::Rect auditButton{209,7,126,38},referenceButton{578,386,352,44},databaseButton{24,386,352,44};
constexpr ui::Rect catalogButton{345,7,142,38},midiButton{497,7,130,38},scriptButton{637,7,133,38},localWavsButton{340,368,230,38},archiveWavsButton{585,368,230,38};
// Jump directly between the two groups, without changing scenario data.
constexpr auto standaloneJump=libui::standaloneButton,campaignJump=libui::campaignButton;
constexpr ui::Rect wavPrev{24,466,190,50},wavPlay{230,466,190,50},
                   wavStop{436,466,190,50},wavNext{642,466,190,50};
void inventoryButtonDraw(SDL_Renderer* r,ui::Rect rect,const std::string& label,bool enabled=true){
    fill(r,rect.x,rect.y,rect.w,rect.h,enabled?Color{47,89,91,255}:Color{54,60,59,255});
    centeredText(r,rect,label,3);
}
// Preserve filenames (including accents and extensions); pixel fitting is done
// at the draw site and unsupported scripts use a replacement glyph.
std::string hudFilename(const std::filesystem::path& path,std::size_t){
    return path.filename().u8string();
}
void drawCatalogScreen(SDL_Renderer* r){
    fill(r,0,0,kWidth,kHeight,{24,29,27,255});
    fill(r,0,0,kWidth,55,{29,48,53,255});
    hudText(r,24,20,"Tham chiếu cơ sở dữ liệu",3);
    inventoryButtonDraw(r,inventoryBack,"Quay lại");
    if(!inventoryReady||dataInventory.databases.empty()){hudText(r,24,100,"Không có danh mục dữ liệu tương thích");return;}
    const auto& d=dataInventory.databases[dbIndex];
    hudText(r,24,80,hudFilename(d.path.parent_path(),24)+" / "+hudFilename(d.path,50),2);
    hudText(r,24,120,"Nhóm âm thanh "+std::to_string(d.sounds),3);
    hudText(r,24,172,"Mã SLP riêng "+std::to_string(d.graphicLinked)+"/"+std::to_string(d.graphicRefs),3);
    hudText(r,24,218,"Mã WAV riêng "+std::to_string(d.waveLinked)+"/"+std::to_string(d.waveRefs),3);
    hudText(r,24,266,"Mã SLP trùng "+std::to_string(d.graphicMultiple)+" - WAV trùng "+std::to_string(d.waveMultiple),2);
    hudText(r,24,296,"Chỉ kiểm tra tiêu đề tại lớp dữ liệu tương ứng; không xác định ưu tiên tải",2);
    hudText(r,24,326,"Mã chưa thấy có thể nằm ngoài phạm vi quét",2);
    hudText(r,24,349,d.database?"Đã đọc cấu trúc đến cuối DAT; không thực thi luật trò chơi":
        d.databaseReport.complete()?"Đã đọc tới cuối tệp nhưng vượt giới hạn giữ dữ liệu":
        "Chưa lưu đủ DAT: "+std::string(dui::sectionName(d.databaseReport.section))+" / Byte "+std::to_string(d.databaseReport.offset),2,910);
    inventoryButtonDraw(r,databaseButton,"Chi tiết DAT",bool(d.database));
    inventoryButtonDraw(r,referenceButton,"Mã tham chiếu",!d.references.empty());
    hudText(r,400,406,std::to_string(dbIndex+1)+"/"+std::to_string(dataInventory.databases.size()),3);
    inventoryButtonDraw(r,wavPrev,"Trang trước",dbIndex>0);
    inventoryButtonDraw(r,wavNext,"Trang sau",dbIndex+1<dataInventory.databases.size());
}
std::string costText(const std::array<cdb::Cost,3>& costs){
    std::string text="Chi phí (mã : lượng : cờ)";
    for(auto c:costs)text+="  "+std::to_string(c.resource)+":"+std::to_string(c.amount)+":"+std::to_string(c.flag);
    return text;
}
std::string realNumber(float value){
    char buff[48];std::snprintf(buff,sizeof buff,"%.4g",double(value));return buff;
}
void datPager(SDL_Renderer* r,std::size_t page,std::size_t count,unsigned size){
    const auto pages=dui::pages(count,size);
    inventoryButtonDraw(r,audit::prev,"Trang trước",page>0);
    inventoryButtonDraw(r,audit::next,"Trang sau",page+1<pages);
    centeredText(r,{242,466,476,50},std::to_string(page+1)+"/"+std::to_string(pages)+" / "+std::to_string(count)+" mục",2);
}
void dataRow(SDL_Renderer* r,ui::Rect b,const std::string& a,const std::string& detail){
    fill(r,b.x,b.y,b.w,b.h,{32,48,54,255});
    hudText(r,b.x+8,b.y+2,a,2,b.w-16);
    hudText(r,b.x+8,b.y+21,detail,2,b.w-16);
}
unsigned detailPageSize(){return datView.tab==dui::Tab::Units?3:7;}
void drawDatabaseScreen(SDL_Renderer* r){
    fill(r,0,0,kWidth,kHeight,{24,29,27,255});
    fill(r,0,0,kWidth,55,{29,48,53,255});
    hudText(r,24,14,"Chi tiết DAT - Chỉ đọc",3,740);
    inventoryButtonDraw(r,inventoryBack,"Quay lại");
    const auto* db=activeDatabase();if(!db)return;
    const auto& summary=dataInventory.databases[dbIndex];
    auto number=[](auto n){return std::to_string(n);};
    auto graphic=[&](int id){
        int slp=cdb::graphicSlp(*db,id);
        auto it=std::find_if(summary.references.begin(),summary.references.end(),[&](const auto& ref){return ref.kind==inventory::MediaKind::Slp&&slp>=0&&ref.id==std::uint32_t(slp);});
        return number(id)+">"+number(slp)+(slp<0?"":it!=summary.references.end()&&it->copies?" (+)":" (?)");
    };
    if(datView.detail!=audit::noIndex&&datView.detail<databaseRows(*db)){
        const auto index=datView.detail;
        if(datView.tab==dui::Tab::Units){
            const auto& u=db->civs[datView.civ].units[index];
            hudText(r,24,69,"Nhóm "+number(datView.civ)+" / Ô "+number(u.slot)+" / ID "+number(u.id)+" / "+u.name,3,910);
            hudText(r,24,102,"Loại "+number(u.type)+" / Lớp "+number(u.category)+" / Máu "+number(u.hp)+" / Tầm nhìn "+realNumber(u.sight)+" / Cờ dùng "+number(u.enabled),2,910);
            if(u.type>=20&&u.type!=90){
                auto stats="Tốc độ "+realNumber(u.speed);
                if(u.type>=50)stats+=" / Tầm "+realNumber(u.range)+" / Tầm tối thiểu "+realNumber(u.minRange)+" / Hồi "+realNumber(u.reload);
                hudText(r,24,128,stats,2,910);
            }
            if(u.type>=70&&u.type!=90){
                hudText(r,24,154,costText(u.costs),2,910);
                hudText(r,24,180,"Tạo tại ô "+number(u.trainAt)+" / Thời gian "+number(u.trainTime)+" / Công nghệ công trình "+number(u.buildingTech),2,910);
            }
            hudText(r,24,206,"Đồ họa: ô > SLP / (+) có tiêu đề / (?) chưa thấy",2,910);
            hudText(r,24,230,"Đứng "+graphic(u.standing)+" / Chết "+graphic(u.dying)+" / Đi "+graphic(u.walking),2,910);
            hudText(r,24,254,"Chạy "+graphic(u.running)+" / Đánh "+graphic(u.attackGraphic)+" / Xây "+graphic(u.construction),2,910);
            if(u.type>=40&&u.type!=90)hudText(r,24,280,(u.type>=50?"Mã đạn "+number(u.projectile)+" / ":"")+"Số nhiệm vụ "+number(u.tasks)+" (chưa thực thi)",2,910);
            else hudText(r,24,280,"Loại bản ghi không có khối nhiệm vụ/chiến đấu",2,910);
            const auto count=databaseDetailRows(*db);
            for(unsigned i=0;i<3;++i){
                const auto k=datView.detailPage*3+i;if(k>=count)break;
                const bool attack=k<u.attacks.size();const auto& a=attack?u.attacks[k]:u.armors[k-u.attacks.size()];
                dataRow(r,{24,308+46*int(i),912,43},attack?"Tấn công":"Giáp","Lớp "+number(a.type)+" / Giá trị "+number(a.amount));
            }
            datPager(r,datView.detailPage,count,3);
        }else if(datView.tab==dui::Tab::Techs){
            const auto& t=db->techs[index];
            hudText(r,24,80,"Ô công nghệ "+number(t.slot)+" / "+t.name,3,910);
            hudText(r,24,134,"Cần "+number(t.required)+" điều kiện / Ô nghiên cứu "+number(t.location),3,910);
            std::string prereq="Các ô điều kiện";for(auto id:t.prerequisites)prereq+="   "+number(id);
            hudText(r,24,182,prereq,3,910);
            hudText(r,24,230,costText(t.costs),3,910);
            hudText(r,24,278,"Thời gian "+number(t.time)+" / Hiệu ứng "+number(t.effect)+" / Loại "+number(t.type),3,910);
            hudText(r,24,326,"Mã biểu tượng "+number(t.icon),3,910);
            hudText(r,24,384,"Các giá trị thô; chưa áp dụng luật nghiên cứu.",2,910);
        }else if(datView.tab==dui::Tab::Effects){
            const auto& e=db->effects[index];
            hudText(r,24,75,"Nhóm hiệu ứng "+number(index)+" / "+e.name,3,910);
            for(unsigned i=0;i<7;++i){
                const auto k=datView.detailPage*7+i;if(k>=e.commands.size())break;
                const auto& c=e.commands[k];
                dataRow(r,audit::row(i),"Lệnh "+number(k)+" / Loại "+number(c.type),"A "+number(c.a)+" / B "+number(c.b)+" / C "+number(c.c)+" / D (bit thô) "+number(c.valueBits));
            }
            datPager(r,datView.detailPage,e.commands.size(),7);
        }
        return;
    }
    for(unsigned i=0;i<dui::tabs.size();++i)inventoryButtonDraw(r,audit::filters(i,dui::tabs.size()),dui::tabs[i],unsigned(datView.tab)==i);
    if(datView.tab==dui::Tab::Overview){
        hudText(r,24,125,summary.path.filename().u8string(),3,910);
        hudText(r,24,170,"Nhóm dữ liệu "+number(db->civs.size())+" / Bản ghi đơn vị "+number(db->units),3,910);
        hudText(r,24,212,"Công nghệ "+number(db->techs.size())+" / Nhóm hiệu ứng "+number(db->effects.size()),3,910);
        hudText(r,24,254,"Lệnh hiệu ứng "+number(db->commands)+" / Ô địa hình "+number(db->terrains.size()),3,910);
        hudText(r,24,296,"SLP địa hình khớp "+number(summary.terrainSlpLinked)+"/"+number(summary.terrainSlpRefs)+" / Định nghĩa bản đồ "+number(db->mapDefinitions),3,910);
        hudText(r,24,352,"Đã đọc đến cuối tệp giải nén. Số bản ghi có thể lặp giữa nhóm.",2,910);
        hudText(r,24,386,"Không chạy hiệu ứng, nhiệm vụ, luật công nghệ hay tạo bản đồ.",2,910);
        return;
    }
    if(datView.tab==dui::Tab::Units&&datView.civ<db->civs.size()){
        const auto& c=db->civs[datView.civ];
        inventoryButtonDraw(r,dui::groupPrev,"Nhóm trước",datView.civ>0);
        inventoryButtonDraw(r,dui::groupNext,"Nhóm sau",datView.civ+1<db->civs.size());
        centeredText(r,{207,108,546,34},number(c.slot)+" / "+c.name,2);
    }
    const auto total=databaseRows(*db);const auto count=dui::pageSize(datView.tab);
    for(unsigned i=0;i<count;++i){
        const auto k=datView.page*count+i;if(k>=total)break;
        const auto row=datView.tab==dui::Tab::Units?dui::unitRow(i):audit::row(i);
        switch(datView.tab){
            case dui::Tab::Terrain:{
                const auto& t=db->terrains[k];
                dataRow(r,row,"Ô "+number(t.slot)+" / "+t.name+(t.enabled?" / Bật":" / Tắt"),
                    "SLP "+number(t.slp)+" / Âm thanh "+number(t.sound)+" / Ô vẽ "+number(t.draw)+" / Tiêu đề khớp "+number(k<summary.terrainCopies.size()?summary.terrainCopies[k]:0));
                break;
            }
            case dui::Tab::Civs:{
                const auto& c=db->civs[k];
                dataRow(r,row,"Nhóm "+number(c.slot)+" / "+c.name,"Bản ghi "+number(c.units.size())+" / Ô đơn vị "+number(c.unitSlots)+" / Hiệu ứng "+number(c.effect));break;
            }
            case dui::Tab::Units:{
                const auto& u=db->civs[datView.civ].units[k];
                dataRow(r,row,"Ô "+number(u.slot)+" / ID "+number(u.id)+" / "+u.name,
                    "Loại "+number(u.type)+" / Máu "+number(u.hp)+" / Tầm nhìn "+realNumber(u.sight)+" / Chạm để xem");break;
            }
            case dui::Tab::Techs:{
                const auto& t=db->techs[k];dataRow(r,row,"Ô "+number(t.slot)+" / "+t.name,"Hiệu ứng "+number(t.effect)+" / Thời gian "+number(t.time)+" / Chạm để xem");break;
            }
            case dui::Tab::Effects:{
                const auto& e=db->effects[k];dataRow(r,row,"Nhóm "+number(k)+" / "+e.name,"Số lệnh "+number(e.commands.size())+" / Chạm để xem");break;
            }
            default:break;
        }
    }
    if(!total)hudText(r,24,164,"Không có bản ghi",3);
    datPager(r,datView.page,total,count);
}
void drawCoverageScreen(SDL_Renderer* r){
    fill(r,0,0,kWidth,kHeight,{24,29,27,255});
    fill(r,0,0,kWidth,55,{29,48,53,255});
    hudText(r,24,14,"Đối chiếu bản đồ - DAT",3,740);
    inventoryButtonDraw(r,inventoryBack,"Quay lại");
    if(compareIndex>=dataInventory.databases.size()||mapIndex>=originalScenarios.size())return;
    const auto& d=dataInventory.databases[compareIndex];
    const auto& e=originalScenarios[mapIndex];
    const auto& c=mapCoverage;
    auto n=[](auto v){return std::to_string(v);};
    hudText(r,24,76,e.path.filename().u8string()+(e.member?" / Mục "+n(e.member):""),2,910);
    inventoryButtonDraw(r,dui::groupPrev,"DAT trước",adjacentDatabase(compareIndex,-1)!=audit::noIndex);
    inventoryButtonDraw(r,dui::groupNext,"DAT sau",adjacentDatabase(compareIndex,1)!=audit::noIndex);
    centeredText(r,{207,108,546,34},d.path.parent_path().filename().u8string()+" / "+d.path.filename().u8string(),2);
    hudText(r,24,153,"Ô địa hình có mã "+n(c.terrainSlots)+"/"+n(c.tiles)+" / Ô đang bật "+n(c.terrainEnabled),2,910);
    hudText(r,24,181,c.objectsValid?"Đối tượng khớp ô: "+n(c.slots)+"/"+n(c.objects)+" / Khớp ID: "+n(c.recordIds)+"/"+n(c.objects):"Chưa đọc vùng đối tượng",2,910);
    hudText(r,24,212,"So với mọi nhóm DAT; chưa xác định nhóm của từng người chơi.",2,910);
    for(unsigned i=0;i<5;++i){
        auto k=coveragePage*5+i;if(k>=c.types.size())break;
        const auto& t=c.types[k];
        auto row=dui::coverageRow(i);
        fill(r,row.x,row.y,row.w,row.h,{32,48,54,255});
        hudText(r,row.x+8,row.y+10,"Mã "+n(t.id)+" / Số lượng "+n(t.count),2,420);
        hudText(r,row.x+456,row.y+10,std::string("Ô: ")+(t.slot?"Có":"Thiếu")+" / ID: "+(t.recordId?"Có":"Thiếu"),2,440);
    }
    datPager(r,coveragePage,c.types.size(),5);
}

void drawMidiScreen(SDL_Renderer* r){
    fill(r,0,0,kWidth,kHeight,{24,29,27,255});
    fill(r,0,0,kWidth,55,{29,48,53,255});
    hudText(r,24,20,"Nghe thử MIDI",3);
    inventoryButtonDraw(r,inventoryBack,"Quay lại");
    const auto& entries=dataInventory.previewMidi;
    hudText(r,24,82,"Luồng sự kiện "+std::to_string(dataInventory.midiEvents.valid)+"/"+std::to_string(dataInventory.midiEvents.seen));
    if(entries.empty()){hudText(r,24,130,"Không có MIDI hỗ trợ",3);return;}
    const auto& e=entries[midiIndex];
    hudText(r,24,122,hudFilename(e.path,90),2);
    hudText(r,24,165,"Định dạng "+std::to_string(e.info.format)+" - Số rãnh "+std::to_string(e.info.tracks),3);
    hudText(r,24,211,"Sự kiện "+std::to_string(e.info.events),3);
    hudText(r,24,257,"Thời lượng (ms) "+std::to_string(e.info.durationMs),3);
    hudText(r,24,306,"Phát tệp trên thiết bị, không tự phát");
    hudText(r,24,362,midiStatus(),3);
    hudText(r,444,362,std::to_string(midiIndex+1)+"/"+std::to_string(entries.size()),3);
    inventoryButtonDraw(r,wavPrev,"Trang trước",midiIndex>0);
    inventoryButtonDraw(r,wavPlay,"Phát");
    inventoryButtonDraw(r,wavStop,"Dừng");
    inventoryButtonDraw(r,wavNext,"Trang sau",midiIndex+1<entries.size());
}
void drawScriptScreen(SDL_Renderer* r){
    fill(r,0,0,kWidth,kHeight,{24,29,27,255});
    fill(r,0,0,kWidth,55,{29,48,53,255});
    hudText(r,24,20,"Kiểm tra tệp kịch bản",3);
    inventoryButtonDraw(r,inventoryBack,"Quay lại");
    const auto& entries=dataInventory.scripts;
    hudText(r,24,82,"Văn bản AI "+std::to_string(dataInventory.ai.valid)+"/"+std::to_string(dataInventory.ai.seen)+
            " - Văn bản PER "+std::to_string(dataInventory.per.valid)+"/"+std::to_string(dataInventory.per.seen));
    if(entries.empty()){hudText(r,24,130,"Không có tệp văn bản hợp lệ",3);return;}
    const auto& e=entries[scriptIndex];
    hudText(r,24,122,hudFilename(e.path,90),2);
    hudText(r,24,165,std::string(e.per?"PER":"AI")+" - byte "+std::to_string(e.bytes),3);
    hudText(r,24,211,"Số dòng "+std::to_string(e.lines)+" - Có nội dung "+std::to_string(e.nonblank),3);
    hudText(r,24,257,"Dòng dài nhất "+std::to_string(e.longestLine)+" byte",3);
    hudText(r,24,306,"Chỉ kiểm tra thông tin văn bản, không chạy kịch bản");
    hudText(r,24,362,std::to_string(scriptIndex+1)+"/"+std::to_string(entries.size()),3);
    inventoryButtonDraw(r,localWavsButton,"AI",!entries.front().per);
    inventoryButtonDraw(r,archiveWavsButton,"PER",entries.back().per);
    inventoryButtonDraw(r,wavPrev,"Trang trước",scriptIndex>0);
    inventoryButtonDraw(r,wavNext,"Trang sau",scriptIndex+1<entries.size());
}
void drawInventoryScreen(SDL_Renderer* r){
    fill(r,0,0,kWidth,kHeight,{24,29,27,255});
    fill(r,0,0,kWidth,55,{29,48,53,255});
    hudText(r,24,14,"Kiểm tra tệp",3,180);
    inventoryButtonDraw(r,auditButton,"Chi tiết",inventoryReady);
    inventoryButtonDraw(r,catalogButton,"Danh mục",inventoryReady);
    inventoryButtonDraw(r,midiButton,"MIDI",inventoryReady);
    inventoryButtonDraw(r,scriptButton,"Kịch bản",inventoryReady);
    inventoryButtonDraw(r,inventoryBack,"Quay lại");
    if(!inventoryReady){
        hudText(r,24,95,inventoryScanning?"Đang quét tệp":inventoryFailed?"Quét thất bại":"Chưa nhập dữ liệu",3);return;
    }
    const auto& d=dataInventory;
    auto counts=[&](int x,int y,const std::string& label,inventory::Count c){
        hudText(r,x,y,label+" "+std::to_string(c.valid)+"/"+std::to_string(c.seen),2,410);
    };
    hudText(r,24,70,"Cấu trúc hợp lệ / tìm thấy",2);
    counts(24,101,"Phiên bản dữ liệu",{d.datCatalog.seen,d.dat.valid});
    counts(24,127,"Bảng DRS",d.drs);
    counts(24,153,"Tiêu đề SCN",d.scenario);
    counts(24,179,"Bảng CPN/CPX",d.campaign);
    counts(24,205,"PCM WAV",d.wav);
    counts(24,231,"Sự kiện MIDI",d.midiEvents);
    counts(24,257,"Văn bản AI",d.ai);
    counts(24,283,"Văn bản PER",d.per);
    hudText(r,444,101,"Mục DRS "+std::to_string(d.drsEntries));
    hudText(r,444,127,"Tiêu đề SLP "+std::to_string(d.drsSlpHeaders)+"/"+std::to_string(d.slpEntries)+" / Bảng khung "+std::to_string(d.slpTablesValid)+"/"+std::to_string(d.drsSlpHeaders));
    hudText(r,444,153,"WAV PCM trong DRS "+std::to_string(d.drsPcmWaves)+"/"+std::to_string(d.drsWaveEntries));
    hudText(r,444,179,"Tiêu đề chiến dịch "+std::to_string(d.campaignClassicHeaders)+"/"+std::to_string(d.campaignMembers));
    hudText(r,444,205,"Bản đồ riêng "+std::to_string(d.standaloneMaps));
    hudText(r,444,231,"Bản đồ chiến dịch "+std::to_string(d.campaignMaps));
    hudText(r,444,257,"Bản đồ có đối tượng "+std::to_string(d.mapsWithObjects)+"/"+std::to_string(originalScenarios.size()));
    hudText(r,444,283,"Lỗi đọc "+std::to_string(d.readErrors));
    hudText(r,24,310,"DAT khác "+std::to_string(d.auxiliaryDat)+" - Danh mục "+std::to_string(d.datCatalog.valid)+"/"+std::to_string(d.datCatalog.seen)+" - Khối DAT đầy đủ "+std::to_string(d.datDeep.valid)+"/"+std::to_string(d.datDeep.seen));
    hudText(r,24,334,d.incomplete||d.mapsLimited||d.audioLimited||d.midiLimited||d.scriptLimited?"Quét giới hạn, số liệu chưa đầy đủ":
        "Tệp cần xem "+std::to_string(d.filesNeedingAttention)+" / Chỉ đọc");
    hudText(r,24,382,"Nghe thử WAV",3);
    inventoryButtonDraw(r,localWavsButton,"Tệp "+std::to_string(d.standaloneWavs),d.standaloneWavs>0);
    inventoryButtonDraw(r,archiveWavsButton,"DRS "+std::to_string(d.archiveWavs),d.archiveWavs>0);
    const bool hasWav=!d.previewWavs.empty();
    hudText(r,24,420,hasWav?std::to_string(wavIndex+1)+"/"+std::to_string(d.previewWavs.size()):"Không có");
    hudText(r,444,420,audioStatus);
    if(hasWav){
        const auto& a=d.previewWavs[wavIndex];
        auto label=hudFilename(a.path,68);
        if(a.size)label+=" / Mã "+std::to_string(a.id);
        hudText(r,24,444,label);
    }
    inventoryButtonDraw(r,wavPrev,"Trang trước",hasWav);
    inventoryButtonDraw(r,wavPlay,"Phát",hasWav);
    inventoryButtonDraw(r,wavStop,"Dừng",hasWav);
    inventoryButtonDraw(r,wavNext,"Trang sau",hasWav);
}

void drawAuditScreen(SDL_Renderer* r){
    fill(r,0,0,kWidth,kHeight,{24,29,27,255});
    fill(r,0,0,kWidth,55,{29,48,53,255});
    const bool files=inventoryPage==InventoryPage::FileAudit,maps=inventoryPage==InventoryPage::Maps;
    const auto* labels=files?audit::fileNames.data():maps?audit::mapNames.data():audit::refNames.data();
    const unsigned count=filterCount();
    hudText(r,24,14,files?"Chi tiết từng tệp":maps?"Danh sách bản đồ":"Mã tham chiếu DAT–DRS",3,740);
    inventoryButtonDraw(r,inventoryBack,"Quay lại");
    for(unsigned i=0;i<count;++i)inventoryButtonDraw(r,audit::filters(i,count),labels[i],auditFilter==i);
    if(auditRows.empty())hudText(r,28,140,"Không có kết quả trong bộ lọc này",3);
    for(unsigned i=0;i<audit::rowsPerPage;++i){
        const auto index=audit::at(auditRows,auditPage,i);
        if(index==audit::noIndex)break;
        const auto box=audit::row(i);
        fill(r,box.x,box.y,box.w,box.h,{32,48,54,255});
        if(files){
            const auto& e=dataInventory.files[index];
            const bool ok=e.state==inventory::FileState::Checked;
            fill(r,box.x,box.y,4,box.h,ok?Color{101,183,153,255}:Color{205,149,87,255});
            hudText(r,box.x+10,box.y+2,e.path.u8string(),2,700);
            hudText(r,box.x+714,box.y+2,audit::stateName(e.state),2,189);
            auto details=std::to_string(e.bytes)+" byte";
            if(e.detail!=inventory::Detail::None)details+=" / "+std::string(audit::detailName(e.detail))+" "+std::to_string(e.checked)+"/"+std::to_string(e.total);
            if(e.slpTablesValid||e.slpTablesInvalid||e.slpTablesLimited)
                details+=" / Bảng khung: "+std::to_string(e.slpTablesValid)+" đạt, "+std::to_string(e.slpTablesInvalid)+" lỗi, "+std::to_string(e.slpTablesLimited)+" giới hạn";
            hudText(r,box.x+10,box.y+22,details,2,890);
        }else if(maps){
            const auto& e=originalScenarios[index];
            auto title=e.path.filename().u8string();
            if(e.member)title+=" / Mục "+std::to_string(e.member);
            hudText(r,box.x+10,box.y+2,title,2,704);
            auto detail=std::to_string(e.width)+" × "+std::to_string(e.height)+" / "+(e.objectsValid?"Đối tượng "+std::to_string(e.objects):"Chưa đọc vùng đối tượng");
            hudText(r,box.x+10,box.y+22,detail,2,700);
            inventoryButtonDraw(r,{box.x+742,box.y+4,162,35},"Xem");
        }else if(dbIndex<dataInventory.databases.size()){
            const auto& e=dataInventory.databases[dbIndex].references[index];
            const std::string info=e.kind==inventory::MediaKind::Slp?"SLP":"WAV";
            hudText(r,box.x+10,box.y+5,info+" / Mã "+std::to_string(e.id),3,430);
            const std::string state=e.copies?e.copies==1?"1 tiêu đề khớp":std::to_string(e.copies)+" tiêu đề cùng mã":"Chưa thấy tiêu đề khớp";
            hudText(r,box.x+455,box.y+(e.invalidCopies?2:11),state,2,445);
            if(e.invalidCopies)hudText(r,box.x+455,box.y+22,std::to_string(e.invalidCopies)+" mục không đạt tiêu đề",2,445);
        }
    }
    hudText(r,250,443,maps?"Chạm dòng để mở bản xem trước":files?"Chỉ kiểm tra định dạng đã hỗ trợ":"Khớp tiêu đề, không xác định ưu tiên tải",2,675);
    inventoryButtonDraw(r,audit::prev,"Trang trước",auditPage>0);
    inventoryButtonDraw(r,audit::next,"Trang sau",auditPage+1<audit::pages(auditRows.size()));
    centeredText(r,{242,466,476,50},std::to_string(auditPage+1)+"/"+std::to_string(audit::pages(auditRows.size()))+" / "+std::to_string(auditRows.size())+" mục",2);
}

libui::State libraryState(){
    const bool ready=inventoryReady&&!transfer.busy();
    const bool hasMap=ready&&mapIndex<originalScenarios.size();
    const bool preview=hasMap&&previewMap.width&&previewMap.height;
    return {transfer.busy(),ready,hasMap,preview,hasMap&&dataInventory.standaloneMaps>0,
        hasMap&&dataInventory.campaignMaps>0,hasMap&&mapIndex>0,
        hasMap&&mapIndex+1<originalScenarios.size(),
        !transfer.busy()&&inventoryFailed&&!storedRoot.empty(),!transfer.busy()&&!hasMap,preview&&adjacentDatabase(audit::noIndex,1)!=audit::noIndex};
}
void drawMapBrowser(SDL_Renderer* r){
    const auto st=libraryState();
    fill(r,0,0,960,540,{18,28,37,255});
    fill(r,0,0,960,55,{29,48,53,255});
    hudText(r,24,14,"Thư viện dữ liệu",3,174);
    inventoryButtonDraw(r,importButton,"Nhập dữ liệu",!st.busy);
    inventoryButtonDraw(r,libui::exploreButton,"Khám phá",st.preview);
    inventoryButtonDraw(r,libui::viewButton,isoPreview?"Nhìn từ trên":"Nhìn phối cảnh",st.preview);
    inventoryButtonDraw(r,libui::playButton,"Về trận đấu");
    fill(r,22,58,916,27,{31,50,62,255});
    const bool partial=inventoryReady&&(dataInventory.incomplete||dataInventory.filesNeedingAttention||dataInventory.readErrors||dataInventory.mapsLimited||
        dataInventory.audioLimited||dataInventory.midiLimited||dataInventory.scriptLimited);
    hudText(r,30,66,libui::status(transfer,!storedRoot.empty(),inventoryScanning,inventoryReady,inventoryFailed,partial),2,680);
    hudText(r,724,66,"Chỉ đọc",2);
    inventoryButtonDraw(r,inventoryButton,"Kiểm tra tệp",st.ready);
    if(!st.hasMap){
        fill(r,22,100,668,388,{24,40,51,255});
        if(st.busy){
            hudText(r,42,124,"Đang nhập",3);
            hudText(r,42,175,"Đã xử lý (MiB) "+std::to_string(transfer.bytes/(1024*1024)),3);
            hudText(r,42,213,"Số tệp đã giữ "+std::to_string(transfer.files),3);
            hudText(r,42,269,"Giữ ứng dụng mở khi sao chép và kiểm tra.",2);
            hudText(r,42,305,"Dữ liệu cũ chỉ được thay thế sau khi xác thực.",2);
            hudText(r,42,351,"Dữ liệu chỉ lưu trên thiết bị.",2);
        }else{
            hudText(r,42,124,inventoryScanning?"Đang kiểm tra tệp":inventoryFailed?"Quét thất bại":
                st.ready?"Không có bản đồ được hỗ trợ":storedRoot.empty()?"Chưa có dữ liệu":"Đã lưu dữ liệu",3);
            hudText(r,42,167,"1. Chạm Nhập dữ liệu.",2);
            hudText(r,42,193,"2. Chọn aoe1.zip hoặc thư mục trò chơi đã giải nén.",2);
            hudText(r,42,219,"3. Chờ kiểm tra rồi mở mục Kiểm tra tệp.",2);
            inventoryButtonDraw(r,libui::emptyImport,"Nhập ZIP hoặc thư mục");
            if(st.canRescan)inventoryButtonDraw(r,libui::rescanButton,"Quét lại tệp");
            hudText(r,42,405,"Không bắt buộc nhập. Chọn Về trận đấu để chơi.",2);
            hudText(r,42,435,"Dữ liệu đã nhập không được dùng trong trận đấu.",2);
        }
        if(st.ready)drawResourceDiagnostics(r);
        return;
    }
    drawResourceDiagnostics(r);
    const auto& entry=originalScenarios[mapIndex];
    auto name=hudFilename(entry.path,65);
    if(entry.member)name+=" / "+std::to_string(entry.member);
    hudText(r,30,98,name,2,660);
    inventoryButtonDraw(r,standaloneJump,"SCN SCX "+std::to_string(dataInventory.standaloneMaps),dataInventory.standaloneMaps>0);
    inventoryButtonDraw(r,campaignJump,"CPN CPX "+std::to_string(dataInventory.campaignMaps),dataInventory.campaignMaps>0);
    hudText(r,30,122,std::to_string(previewMap.width)+" X "+std::to_string(previewMap.height));
    int previewX=310,previewY=142,previewW=340,previewH=340;
    if(previewMap.width&&previewMap.height){
        const auto& m=previewMap;
        if(m.width>=m.height){previewH=std::max(1,int(340ull*m.height/m.width));previewY+=(340-previewH)/2;}
        else{previewW=std::max(1,int(340ull*m.width/m.height));previewX+=(340-previewW)/2;}
        fill(r,300,132,360,360,{12,24,27,255});
        if(isoPreview){
            const float scale=330.f/(m.width+m.height);
            for(unsigned y=0;y<m.height;++y)for(unsigned x=0;x<m.width;++x){
                unsigned t=m.tiles[3*(y*m.width+x)],e=m.tiles[3*(y*m.width+x)+1];
                int px=int(310+(x+float(m.height)-y)*scale),py=int(142+(x+y)*scale*.5f-e*scale*.25f);
                fill(r,px,py,std::max(1,int(scale+1)),std::max(1,int(scale*.5f+1)),{Uint8(40+(t*53)%160),Uint8(45+(t*31)%160),Uint8(40+(t*71+e*9)%160),255});
            }
        }else{
            refreshPreviewTexture(r);
            if(previewTexture){
                SDL_Rect destination{previewX,previewY,previewW,previewH};
                SDL_RenderCopy(r,previewTexture,nullptr,&destination);
            }else hudText(r,previewX,previewY,"Lỗi hình xem trước");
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
            if(isoPreview){float scale=330.f/(m.width+m.height);x=int(310+(o.x+m.height-o.y)*scale);y=int(142+(o.x+o.y)*scale*.5f);}
            fill(r,x,y,1,1,colors[o.owner]);
        }
        hudText(r,30,146,m.objectsValid?"Đối tượng "+std::to_string(m.objects.size()):"Dữ liệu đối tượng lỗi",2,260);
        for(unsigned i=0;i<9;++i){
            fill(r,30,171+int(i)*24,10,10,colors[i]);
            hudText(r,48,171+int(i)*24,std::to_string(i)+": "+std::to_string(counts[i]));
        }
    }else hudText(r,30,146,"Giải mã bản đồ thất bại");
    inventoryButtonDraw(r,libui::previousButton,"Trang trước",st.previous);
    inventoryButtonDraw(r,libui::nextButton,"Trang sau",st.next);
    inventoryButtonDraw(r,libui::mapsButton,"Danh sách "+std::to_string(mapIndex+1)+"/"+std::to_string(originalScenarios.size()));
    inventoryButtonDraw(r,libui::compareButton,"Đối chiếu DAT",st.canCompare);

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
    hudText(r,20,20,"Địa hình đã nhập - chỉ khám phá",2);hudText(r,820,20,"Quay lại",3);
}
std::vector<uint8_t> explored(boardColumns()*boardRows(),0),visible(boardColumns()*boardRows(),0);
bool seenAt(float x,float y,bool current){
    int tx=int(std::lround(x)),ty=int(std::lround(y));
    if(tx<0||ty<0||tx>=boardColumns()||ty>=boardRows())return false;
    return (current?visible:explored)[ty*boardColumns()+tx];
}
void updateVision(){
    const auto cells=std::size_t(field.board().cells());
    if(explored.size()!=cells)explored.assign(cells,0);
    visible.assign(cells,0);
    auto reveal=[](float x,float y,int radius){
        for(int ty=std::max(0,int(std::floor(y))-radius);ty<std::min(boardRows(),int(std::ceil(y))+radius+1);++ty)
            for(int tx=std::max(0,int(std::floor(x))-radius);tx<std::min(boardColumns(),int(std::ceil(x))+radius+1);++tx)
                if(rts::Match::inSight(x,y,radius,{tx,ty}))visible[ty*boardColumns()+tx]=explored[ty*boardColumns()+tx]=1;
        return false;
    };
    field.visitSight(0,reveal);
}
void centerField(){
    const auto base=rts::homeCell(field.mission,0);
    cameraX=-(base.x-base.y-8)*20;
    cameraY=ui::viewport.y+ui::viewport.h/2-85-(base.x+base.y)*10;
    zoom=1.4f;clampCamera();
}
void resetField(rts::Mission mission=rts::Mission::Outpost,rts::Difficulty difficulty=rts::Difficulty::Standard,
                unsigned mapCode=rts::defaultMapCode){
    field.reset(mission,difficulty,mapCode);fieldSpeed=rts::Speed::Normal;missionMenu=guideOpen=producerOpen=economyOpen=armyOpen=plannerOpen=statsOpen=false;pendingCancelSite=0;inspectedNode=-1;selection.clear();squads.clear();selectedBuilding=0;rallyMode=false;placing.reset();placementSite.reset();boxSelect=fieldPaused=restartPrompt=confirmLoad=attackMoveMode=patrolMode=waypointMode=escortMode=false;
    fieldStatus=std::string(rts::missionGoal(mission))+" / "+rts::difficultyName(difficulty);commandPage=ui::Page::Economy;
    explored.assign(std::size_t(field.board().cells()),0);visible.assign(explored.size(),0);
    centerField();updateVision();
}
void initSaveSlots(){
#ifdef __ANDROID__
    const char* root=SDL_AndroidGetInternalStoragePath();
    if(root){manualSlot=std::filesystem::path(root)/"outpost_manual.sav";autoSlot=std::filesystem::path(root)/"outpost_auto.sav";}
#else
    char* root=SDL_GetPrefPath("Outpost","Field");
    if(root){manualSlot=std::filesystem::path(root)/"outpost_manual.sav";autoSlot=std::filesystem::path(root)/"outpost_auto.sav";SDL_free(root);}
#endif
    autoSaveEnabled=!autoSlot.empty();
    campaignProgress={};campaignDirty=false;campaignWritable=false;
    campaignStatus="Chưa có bộ nhớ hồ sơ";
    if(!autoSlot.empty()){
        campaignSlot=autoSlot.parent_path()/"outpost_campaign.dat";
        std::error_code ec;
        const bool exists=std::filesystem::exists(campaignSlot,ec);
        if(!ec&&(!exists||rts::campaign::read(campaignSlot,campaignProgress))){
            campaignWritable=true;campaignStatus.clear();
        }else campaignStatus="Hồ sơ không đọc được - giữ nguyên tệp";
    }
}
void recordCampaign(){
    if(campaignProgress.record(field))campaignDirty=true;
    if(campaignDirty&&campaignWritable){
        if(rts::campaign::write(campaignSlot,campaignProgress)){campaignDirty=false;campaignStatus.clear();}
        else campaignStatus="Chưa ghi được hồ sơ";
    }
}
bool saveField(bool automatic){
    recordCampaign();
    if(automatic&&!autoSaveEnabled)return false;
    rts::save::Snapshot s;s.match=field;s.cameraX=cameraX;s.cameraY=cameraY;s.zoom=zoom;s.sounds=fieldSounds;s.speed=fieldSpeed;
    s.squads=squads;s.formation=formation;s.selection=selection;s.selectedBuilding=selectedBuilding;
    updateVision();s.explored=explored;
    const bool ok=rts::save::write(automatic?autoSlot:manualSlot,s);
    if(!ok&&automatic){autoSaveEnabled=false;SDL_Log("Local autosave unavailable");}
    return ok;
}
bool loadField(bool automatic){
    rts::save::Snapshot s;
    if(!rts::save::read(automatic?autoSlot:manualSlot,s))return false;
    field=std::move(s.match);missionMenu=guideOpen=producerOpen=economyOpen=armyOpen=plannerOpen=statsOpen=false;pendingCancelSite=0;inspectedNode=-1;squads=std::move(s.squads);formation=s.formation;cameraX=s.cameraX;cameraY=s.cameraY;zoom=s.zoom;fieldSounds=s.sounds;fieldSpeed=s.speed;stopFieldAudio();clampCamera();
    explored.assign(s.explored.begin(),s.explored.end());updateVision();
    selection=std::move(s.selection);selectedBuilding=s.selectedBuilding;rallyMode=false;placing.reset();placementSite.reset();boxSelect=restartPrompt=confirmLoad=attackMoveMode=patrolMode=waypointMode=escortMode=false;fieldPaused=true;
    recordCampaign();
    fieldStatus="Đã tải trận - chạm Tiếp tục";commandPage=ui::Page::Match;
    return true;
}
bool commandActive(const ui::Command& c){
    if(c.action>=ui::Action::Set1&&c.action<=ui::Action::Recall3){
        const auto index=static_cast<unsigned>(c.action)-static_cast<unsigned>(ui::Action::Set1);
        return index%2!=0&&!rts::ControlGroups::live(field,0,squads.groups[index/2]).empty();
    }
    if(c.action==ui::Action::CancelBuild)return pendingCancelSite!=0;
    if(c.action==ui::Action::Formation)return formation!=rts::Formation::Compact;
    if(c.action==ui::Action::Box)return boxSelect;
    if(c.action==ui::Action::AttackMove)return attackMoveMode;
    if(c.action==ui::Action::Patrol)return patrolMode;
    if(c.action==ui::Action::Waypoint)return waypointMode;
    if(c.action==ui::Action::Escort)return escortMode;
    if(c.action==ui::Action::Sound)return fieldSounds;
    if(c.action==ui::Action::Rally)return rallyMode;
    if(c.action==ui::Action::Pause)return fieldPaused;
    if(c.action==ui::Action::Speed)return fieldSpeed!=rts::Speed::Normal;
    if(auto kind=buildAction(c.action))return placing&&*placing==*kind;
    if(auto kind=researchAction(c.action))return field.teams[0].research==*kind;
    return false;
}
void drawUiButton(SDL_Renderer* r,ui::Rect rect,const std::string& label,bool active=false){
    fill(r,rect.x,rect.y,rect.w,rect.h,active?Color{45,109,104,255}:Color{42,56,65,255});
    fill(r,rect.x,rect.y+rect.h-3,rect.w,3,active?Color{104,204,177,255}:Color{65,84,94,255});
    centeredText(r,{rect.x,rect.y,rect.w,rect.h-3},label);
}
std::string actionCost(ui::Action action){
    if(action==ui::Action::CancelBuild&&field.cancelConstructionCheck(0,selectedBuilding)==rts::Result::Ok){
        const auto refund=costLabel(field.constructionRefund(0,selectedBuilding));
        return "Hoàn "+(refund.empty()?std::string("0"):refund);
    }
    if(auto kind=buildAction(action))return costLabel(rts::spec(*kind).cost);
    if(auto kind=trainAction(action))return costLabel(rts::spec(*kind).cost);
    if(auto kind=researchAction(action)){
        const auto offer=field.researchOffer(0,*kind);
        if(offer.targetLevel>3)return "Mức tối đa";
        return costLabel(offer.cost);
    }
    return {};
}
void contextBar(SDL_Renderer* r,int x,int y,int w,int done,int total,Color color){
    fill(r,x,y,w,4,{14,26,35,255});
    if(total>0)fill(r,x,y,w*std::clamp(done,0,total)/total,4,color);
}
void drawContextHud(SDL_Renderer* r){
    const auto& t=field.teams[0];
    fill(r,22,74,454,24,{31,50,62,255});
    fill(r,482,74,456,24,{31,50,62,255});
    std::string status;
    int done=0,total=0;
    if(const auto* b=field.building(selectedBuilding)){
        const auto& info=rts::spec(b->kind);
        status=std::string(info.name)+" Máu "+std::to_string(b->hp);
        if(!b->complete()){
            status+=" Xây "+std::to_string(100*b->work/std::max(1,info.work))+"%";
            done=b->work;total=info.work;
        }else if(!b->queue.empty()){
            const auto& job=rts::spec(b->queue.front());
            status+=" / "+std::string(job.name)+" "+offers::productionStatus(field,*b);
            status+=" Chờ "+std::to_string(b->queue.size());
            total=job.train;done=total-b->trainRemaining;
        }else{
            if(b->rallyNode>=0)status+=std::string(" / Thu thập ")+eco::resourceNames[field.nodes[b->rallyNode].kind];
            else if(b->hasRally)status+=" Đã tập kết";
            if(b->kind==rts::BuildingKind::Clinic)status+=field.teams[0].stock[3]?" / Hồi máu gần trạm":" / Thiếu tiếp tế";
            if(b->kind==rts::BuildingKind::Exchange)status+=b->cooldown?" / Chờ đổi "+std::to_string((b->cooldown+rts::hz-1)/rts::hz)+"s":" / Có thể trao đổi";
            done=b->hp;total=info.hp;
        }
    }else if(inspectable(inspectedNode)){
        const auto& node=field.nodes[inspectedNode];
        const auto workers=std::count_if(field.units.begin(),field.units.end(),[](const auto& u){
            return u.hp>0&&u.owner==0&&u.kind==rts::UnitKind::Crew&&eco::workNode(field,u)==inspectedNode;
        });
        status=std::string(eco::resourceNames[node.kind])+" còn "+std::to_string(node.remaining)+" / "+std::to_string(workers)+" công nhân";
    }else if(selection.size()==1){
        if(const auto* u=field.unit(selection.front())){
            float targetX=0,targetY=0;
            const char* order=u->lastSeenTarget&&!field.attackPosition(*u,targetX,targetY)?
                "Tìm mục tiêu":rts::orderName(u->order);
            status=std::string(rts::spec(u->kind).name)+" "+order+" Máu "+std::to_string(u->hp);
            if(u->order==rts::Order::Escort){
                if(const auto* leader=field.unit(u->target))status+=" "+std::string(rts::spec(leader->kind).name);
            }else if(u->kind!=rts::UnitKind::Crew)status+=" / "+std::string(rts::stanceName(u->stance));
            if(u->cargo>0)status+=" Hàng "+std::to_string(u->cargo);
            if(!u->waypoints.empty())status+=" / Chờ "+std::to_string(u->waypoints.size());
            done=u->hp;total=rts::spec(u->kind).hp;
        }
    }else if(!selection.empty()){
        unsigned patrolling=0;
        for(auto id:selection)if(auto* u=field.unit(id)){
            done+=u->hp;total+=rts::spec(u->kind).hp;patrolling+=u->order==rts::Order::Patrol;
        }
        status=std::to_string(selection.size())+" đã chọn / "+std::to_string(patrolling)+" tuần tra";
    }else{
        const auto idle=std::count_if(field.units.begin(),field.units.end(),[](const auto& u){
            return u.owner==0&&u.hp>0&&u.kind==rts::UnitKind::Crew&&u.order==rts::Order::Idle;
        });
        status=std::to_string(idle)+" công nhân rảnh / Chọn quân hoặc nhà";
    }
    hudText(r,30,74,status,2,438);
    contextBar(r,30,90,438,done,total,{111,190,165,255});
    const char* names[]{"Không có","Nâng cấp","Sức mạnh","Giáp","Hậu cần"};
    int duration=rts::Match::researchDuration(t.research);
    if(duration){
        hudText(r,490,74,std::string("Nghiên cứu ")+names[unsigned(t.research)]+" "+std::to_string((t.researchRemaining+rts::hz-1)/rts::hz)+" giây / "+std::to_string(rts::Match::researchJobs(t))+" lệnh",2);
        contextBar(r,490,90,440,duration-t.researchRemaining,duration,{228,181,91,255});
    }else hudText(r,490,74,"Công nghệ / Sức mạnh "+std::to_string(t.power)+" Giáp "+std::to_string(t.armor)+" Hậu cần "+std::to_string(t.logistics),2);
}
void drawProducerPanel(SDL_Renderer* r){
    const auto ids=offers::producers(field,0);
    const unsigned pages=std::max(1u,unsigned((ids.size()+ui::producersPerPage-1)/ui::producersPerPage));
    if(producerPage>=pages){producerPage=pages-1;clearProducerJob();}
    const auto panel=ui::producerPanel;
    fill(r,panel.x,panel.y,panel.w,panel.h,{15,32,45,255});
    fill(r,panel.x,panel.y,panel.w,4,{83,213,202,255});
    hudText(r,108,94,"Công trình sản xuất",3,500);
    hudText(r,650,105,std::to_string(producerPage+1)+"/"+std::to_string(pages),2);
    hudText(r,108,122,"Chạm tên nhà để chọn; chạm ô lệnh để quản lý / Tạm dừng",2,744);
    if(ids.empty())hudText(r,108,203,"Chưa có công trình sản xuất",3);
    for(unsigned row=0;row<ui::producersPerPage;++row){
        const auto i=producerPage*ui::producersPerPage+row;
        if(i>=ids.size())break;
        const auto* b=field.building(ids[i]);if(!b)continue;
        const auto q=ui::producerRow(row);
        fill(r,q.x,q.y,q.w,q.h,b->id==selectedBuilding?Color{38,84,81,255}:Color{31,50,62,255});
        hudText(r,q.x+8,q.y+3,std::string(rts::spec(b->kind).name)+"  "+std::to_string(b->cell.x)+"/"+std::to_string(b->cell.y),2,218);
        const auto info=b->complete()?"Máu "+std::to_string(b->hp)+"  Chờ "+std::to_string(b->queue.size())+"/3"+(b->hasRally?" Tập kết":""):
            "Xây "+std::to_string(100*b->work/std::max(1,rts::spec(b->kind).work))+"%";
        hudText(r,q.x+8,q.y+20,info,2,218);
        for(unsigned j=0;j<3;++j){
            const auto cell=ui::queueSlot(row,j);
            const bool has=j<b->queue.size(),active=has&&j==0;
            const bool chosen=has&&b->id==producerJobId&&j==producerJobSlot;
            fill(r,cell.x,cell.y,cell.w,cell.h,chosen?Color{102,89,49,255}:active?Color{45,109,104,255}:has?Color{43,65,76,255}:Color{20,37,47,255});
            hudText(r,cell.x+5,cell.y+1,has?rts::spec(b->queue[j]).name:"Trống",2,cell.w-10);
            hudText(r,cell.x+5,cell.y+17,offers::jobStatus(field,*b,j),1,cell.w-10);
            if(active){const auto& job=rts::spec(b->queue.front());contextBar(r,cell.x+5,cell.y+30,cell.w-10,job.train-b->trainRemaining,job.train,{111,190,165,255});}
            if(chosen)fill(r,cell.x,cell.y,cell.w,2,{240,199,107,255});
        }
    }
    const bool canCancel=field.queueJobCheck(0,producerJobId,producerJobSlot)==rts::Result::Ok;
    const bool canPrioritize=field.prioritizeCheck(0,producerJobId,producerJobSlot)==rts::Result::Ok;
    std::string detail="Chọn một ô lệnh để đổi thứ tự hoặc hủy.";
    if(canCancel){
        const auto* b=field.building(producerJobId);
        const auto kind=b->queue[producerJobSlot];
        detail=std::string(rts::spec(kind).name)+" / Hoàn "+costLabel(rts::spec(kind).cost);
        if(producerJobSlot==0)detail+=" / Hủy sẽ mất tiến độ lệnh đầu";
    }
    hudText(r,108,339,producerStatus.empty()?detail:producerStatus,2,744);
    drawUiButton(r,ui::producerPriority,"Lên kế tiếp",canPrioritize);
    drawUiButton(r,ui::producerCancelJob,"Hủy lệnh",canCancel);
    hudText(r,485,369,canCancel?(producerJobSlot==0?"Lệnh đang huấn luyện":"Lệnh đang chờ"):"Chưa chọn lệnh",2,360);
    if(producerPage>0)drawUiButton(r,ui::producerPrev,"Trang trước");
    if(producerPage+1<pages)drawUiButton(r,ui::producerNext,"Trang sau");
    drawUiButton(r,ui::producerPlan,"Lô huấn luyện");
    drawUiButton(r,ui::producerClose,"Đóng");
}
void drawArmyPanel(SDL_Renderer* r){
    const auto summary=army::summarize(field,0,selection);
    const auto chosen=army::selectedCombat(field,0,selection);
    const auto p=ui::armyPanel;
    fill(r,p.x,p.y,p.w,p.h,{15,32,45,255});fill(r,p.x,p.y,p.w,4,{83,213,202,255});
    hudText(r,108,94,"Quản lý quân đội",3,420);
    hudText(r,550,104,"Đã chọn "+std::to_string(chosen.size())+" quân / Tạm dừng",2,302);
    for(unsigned i=0;i<summary.size();++i){
        const auto row=ui::armyRow(i);const auto& v=summary[i];
        fill(r,row.x,row.y,row.w,row.h,{31,50,62,255});
        hudText(r,row.x+8,row.y+2,rts::unitSpecs[i].name,2,165);
        hudText(r,280,row.y+2,"Số "+std::to_string(v.count)+" / Chọn "+std::to_string(v.selected),2,145);
        hudText(r,424,row.y+2,"Bị thương "+std::to_string(v.wounded),2,137);
        hudText(r,565,row.y+2,"Rảnh "+std::to_string(v.idle),2,139);
        contextBar(r,row.x+8,row.y+25,592,v.hp,v.maxHp,{111,190,165,255});
        drawUiButton(r,ui::armySelect(i),"Chọn loại",v.count&&v.selected==v.count);
    }
    drawUiButton(r,ui::armyWounded,"Quân bị thương",!army::combat(field,0,true).empty());
    drawUiButton(r,ui::armyAll,"Toàn quân",!army::combat(field,0).empty());
    drawUiButton(r,ui::armyRetreat,"Về căn cứ",!chosen.empty());
    const bool hurt=std::any_of(chosen.begin(),chosen.end(),[](rts::Id id){const auto* u=field.unit(id);return u&&u->hp<rts::spec(u->kind).hp;});
    drawUiButton(r,ui::armyHeal,"Đến trạm y tế",hurt&&field.hasClinic(0));
    hudText(r,108,375,armyStatus.empty()?"Chọn quân; chế độ bên dưới chỉ điều khiển tự đánh khi rảnh.":armyStatus,2,744);
    drawUiButton(r,ui::armyDefensive,"Tự vệ",army::allStance(field,0,selection,rts::Stance::Defensive));
    drawUiButton(r,ui::armyAssault,"Công kích",army::allStance(field,0,selection,rts::Stance::Assault));
    drawUiButton(r,ui::armyPassive,"Thụ động",army::allStance(field,0,selection,rts::Stance::Passive));
    drawUiButton(r,ui::armyClose,"Đóng");
}
void drawEconomyPanel(SDL_Renderer* r){
    const auto summary=eco::summarize(field,0,knownTile);
    const auto selected=eco::workers(field,0,eco::Scope::Selected,selection).size();
    const int eligible=economyScope==eco::Scope::Idle?summary.idle:int(selected);
    const auto p=ui::economyPanel;
    fill(r,p.x,p.y,p.w,p.h,{15,32,45,255});fill(r,p.x,p.y,p.w,4,{83,213,202,255});
    hudText(r,120,108,"Quản lý kinh tế",3,300);
    hudText(r,400,112,"Công nhân "+std::to_string(summary.crew)+" / Xây, sửa "+std::to_string(summary.building)+" / Tạm dừng",2,438);
    drawUiButton(r,ui::economyIdle,"Dân rảnh: "+std::to_string(summary.idle),economyScope==eco::Scope::Idle);
    drawUiButton(r,ui::economySelected,"Dân đã chọn: "+std::to_string(selected),economyScope==eco::Scope::Selected);
    drawUiButton(r,ui::economyAllIdle,"Chọn dân rảnh");
    drawUiButton(r,ui::economyQuantity,economyAll?"Số lượng: Tất cả":"Số lượng: 1",economyAll);
    for(unsigned i=0;i<4;++i){
        auto q=ui::economyRow(i);const auto& data=summary.resources[i];
        fill(r,q.x,q.y,q.w,q.h,{31,50,62,255});
        hudText(r,128,q.y+1,eco::resourceNames[i],3,112);
        hudText(r,128,q.y+21,"Kho "+std::to_string(data.stock),2,120);
        hudText(r,254,q.y+9,"Đang mang "+std::to_string(data.cargo),2,130);
        hudText(r,388,q.y+9,"Dân "+std::to_string(data.collectors),2,90);
        hudText(r,490,q.y+1,"Nguồn thấy: "+std::to_string(data.sites),2,186);
        hudText(r,490,q.y+21,"Còn "+std::to_string(data.remaining),2,186);
        drawUiButton(r,ui::economyAssign(i),eligible&&data.sites?"Phân công":"Chưa sẵn sàng",eligible&&data.sites);
    }
    hudText(r,120,357,economyStatus.empty()?"Chọn số lượng và phân công vào nguồn đang nhìn thấy.":economyStatus,2,720);
    hudText(r,120,388,"Đang chuyển hàng riêng: "+std::to_string(summary.returning)+"  /  Việc khác: "+std::to_string(summary.other),2,552);
    drawUiButton(r,ui::economyClose,"Đóng");
}
void drawPlannerPanel(SDL_Renderer* r){
    const auto p=planner::panel;
    const auto& t=field.teams[0];
    const auto jobs=rts::Match::researchJobs(t);
    fill(r,p.x,p.y,p.w,p.h,{15,32,45,255});fill(r,p.x,p.y,p.w,4,{83,213,202,255});
    hudText(r,84,80,"Điều phối căn cứ",3,520);
    hudText(r,650,85,"Trận tạm dừng",2,226);
    for(unsigned i=0;i<planner::tabNames.size();++i)
        drawUiButton(r,planner::tab(i),planner::tabNames[i],static_cast<unsigned>(plannerView.tab)==i);
    if(plannerView.tab==planner::Tab::Research){
        hudText(r,84,145,"Xếp nâng cấp tiếp theo",2,382);
        hudText(r,494,145,"Đã trả trước / "+std::to_string(jobs)+"/4 lệnh",2,382);
        for(unsigned i=0;i<4;++i){
            const auto kind=static_cast<rts::Research>(i+1);
            const auto offer=field.researchOffer(0,kind);
            const auto info=planner::researchButton(field,0,kind);
            const auto row=planner::researchRow(i);
            fill(r,row.x,row.y,row.w,row.h,{31,50,62,255});
            hudText(r,row.x+6,row.y+2,std::string(rts::researchName(kind))+" "+std::to_string(rts::researchLevel(t.levels(),kind))+
                (offer.targetLevel<=3?" > "+std::to_string(offer.targetLevel):" / Tối đa"),2,272);
            hudText(r,row.x+6,row.y+21,offer.result==rts::Result::Ok?
                costLabel(offer.cost)+" / "+info.detail:info.detail,2,272);
            drawUiButton(r,planner::enqueue(i),"Xếp",offer.result==rts::Result::Ok);
        }
        auto levels=t.levels();int wait=0;
        for(unsigned i=0;i<rts::researchJobLimit;++i){
            const auto row=planner::jobRow(i);const auto kind=rts::Match::researchJob(t,i);
            const bool exists=kind!=rts::Research::None,selected=exists&&plannerView.selected==i;
            fill(r,row.x,row.y,row.w,row.h,selected?Color{103,86,48,255}:exists?Color{31,64,72,255}:Color{24,40,51,255});
            if(!exists){hudText(r,row.x+8,row.y+10,"Trống",2,366);continue;}
            const auto paid=rts::researchPrice(levels,kind);
            const auto duration=i==0?t.researchRemaining:rts::Match::researchDuration(kind);
            hudText(r,row.x+8,row.y+2,std::to_string(i+1)+". "+rts::researchName(kind)+" mức "+std::to_string(rts::researchLevel(levels,kind)+1),2,366);
            hudText(r,row.x+8,row.y+21,(i==0?"Còn ":"Xong sau ")+std::to_string((wait+duration+rts::hz-1)/rts::hz)+" giây / "+costLabel(paid),2,366);
            if(i==0)contextBar(r,row.x+6,row.y+38,row.w-12,rts::Match::researchDuration(kind)-duration,rts::Match::researchDuration(kind),{111,190,165,255});
            wait+=duration;rts::applyResearch(levels,kind);
        }
        if(plannerView.cancellable(t)){
            const auto kind=rts::Match::researchJob(t,plannerView.selected);
            hudText(r,84,351,std::string("Hủy từ ")+rts::researchName(kind)+" / "+std::to_string(jobs-plannerView.selected)+" lệnh",2,400);
            hudText(r,84,371,"Hoàn "+costLabel(rts::Match::researchReserved(t,plannerView.selected)),2,400);
            drawUiButton(r,planner::cancel,"Hủy từ lệnh đã chọn",true);
        }else{
            hudText(r,84,353,"Chạm lệnh để xem phần hoàn.",2,400);
            hudText(r,84,373,"Hủy từ lệnh đó đến hết hàng.",2,400);
            drawUiButton(r,planner::cancel,"Chưa chọn lệnh",false);
        }
    }else if(plannerView.tab==planner::Tab::Training){
        const auto* b=field.building(selectedBuilding);
        const bool canScope=b&&b->owner==0&&rts::Match::producer(b->kind);
        const auto preferred=plannerView.preferred&&canScope?selectedBuilding:0;
        const auto pop=field.population(0),queued=field.queued(0),cap=field.capacity(0);
        hudText(r,84,143,"Đang sống "+std::to_string(pop)+" + Chờ "+std::to_string(queued)+" / "+std::to_string(cap),2,520);
        drawUiButton(r,planner::trainScope,preferred?std::string("Nhà: ")+rts::spec(b->kind).name:canScope?"Tự chọn nhà (đổi)":"Tự chọn nhà",canScope);
        for(unsigned i=0;i<rts::unitSpecs.size();++i){
            const auto kind=static_cast<rts::UnitKind>(i);const auto row=planner::trainRow(i);
            const auto one=field.trainingBatchOffer(0,kind,1,preferred);
            const auto three=field.trainingBatchOffer(0,kind,3,preferred);
            fill(r,row.x,row.y,row.w,row.h,{31,50,62,255});
            hudText(r,row.x+8,row.y+1,rts::spec(kind).name,2,232);
            hudText(r,row.x+8,row.y+18,costLabel(rts::spec(kind).cost)+" / Cấp "+std::to_string(rts::spec(kind).tier),1,232);
            hudText(r,row.x+250,row.y+8,three.accepted?"Có thể "+std::to_string(three.accepted)+"/3":rts::resultText(three.limit),2,226);
            drawUiButton(r,planner::trainButton(i,1),"Xếp 1",one.accepted>0);
            drawUiButton(r,planner::trainButton(i,3),"Xếp "+std::to_string(three.accepted)+"/3",three.accepted>0);
        }
        hudText(r,84,362,"Lô tối đa 3, chỉ trừ tiền số lệnh nhận được.",2,792);
        hudText(r,84,382,"Tự chọn nhà ít tắc và ít việc; không vượt chỗ dân.",2,792);
    }else if(plannerView.tab==planner::Tab::Budget){
        const auto b=planner::budget(field,0);
        hudText(r,84,150,"Tài nguyên trong kho và chi phí đã trả cho các lệnh còn chờ",2,792);
        const std::array<const char*,5> headers{"Loại","Trong kho","Huấn luyện","Nghiên cứu","Tổng đã trả"};
        for(unsigned i=0;i<headers.size();++i)hudText(r,92+156*int(i),177,headers[i],2,150);
        for(unsigned i=0;i<4;++i){
            const auto row=planner::budgetRow(i);
            fill(r,row.x,row.y,row.w,row.h,{31,50,62,255});
            const std::array<std::string,5> vals{eco::resourceNames[i],std::to_string(b.available[i]),std::to_string(b.training[i]),std::to_string(b.research[i]),std::to_string(b.paid[i])};
            for(unsigned j=0;j<vals.size();++j)hudText(r,92+156*int(j),row.y+8,vals[j],2,150);
        }
        hudText(r,84,370,"Không cộng tiền đã trả vào kho; không gồm chi phí xây dựng.",2,792);
    }else{
        hudText(r,84,151,"Tài nguyên muốn dùng (trừ trực tiếp trong kho)",2,792);
        hudText(r,84,224,"Tài nguyên muốn nhận",2,792);
        for(unsigned i=0;i<4;++i){
            const auto label=std::string(eco::resourceNames[i])+" "+std::to_string(t.stock[i]);
            drawUiButton(r,planner::tradeResource(i,false),label,plannerView.sell==i);
            drawUiButton(r,planner::tradeResource(i,true),label,plannerView.buy==i);
        }
        if(plannerView.sell==plannerView.buy)hudText(r,84,297,"Chọn hai loại tài nguyên khác nhau.",2,792);
        else hudText(r,84,297,std::string(eco::resourceNames[plannerView.sell])+" > "+eco::resourceNames[plannerView.buy]+" / Phí 40%",2,792);
        for(int amount:{10,30}){
            const auto offer=field.tradeOffer(0,plannerView.sell,plannerView.buy,amount);
            auto button=amount==10?planner::tradeSmall:planner::tradeLarge;
            drawUiButton(r,button,"Đổi "+std::to_string(amount)+" lấy "+std::to_string(amount*3/5)+" / "+planner::tradeStatus(offer),offer.result==rts::Result::Ok);
        }
        hudText(r,84,381,"Cần trạm đổi cấp 2 đã xây xong; mỗi trạm chờ 5 giây trong trận.",2,792);
    }
    hudText(r,84,412,plannerStatus.empty()?(plannerView.tab==planner::Tab::Research?"Chạm tên nâng cấp để xem tác dụng.":"Đóng để trở về trận đấu."):plannerStatus,2,646);
    drawUiButton(r,planner::close,"Đóng");
}

void drawStatsPanel(SDL_Renderer* r){
    const auto p=report::panel;
    fill(r,p.x,p.y,p.w,p.h,{15,32,45,255});
    fill(r,p.x,p.y,p.w,4,{83,213,202,255});
    hudText(r,114,87,field.result?"Thống kê cuối trận":"Thống kê trận",3,440);
    hudText(r,570,90,rts::campaign::timeLabel(field.elapsed),2,276);
    for(unsigned i=0;i<report::tabs.size();++i)
        drawUiButton(r,report::tab(i),report::tabs[i],static_cast<unsigned>(statsTab)==i);
    hudText(r,124,160,"Chỉ số",2,330);
    hudText(r,495,160,"Bạn",2,150);
    hudText(r,680,160,"Đối phương",2,160);
    for(unsigned i=0;i<report::rowCount;++i){
        const auto q=report::row(i);
        fill(r,q.x,q.y,q.w,q.h,i%2?Color{29,48,60,255}:Color{36,57,69,255});
        hudText(r,q.x+10,q.y+2,report::label(statsTab,i),2,360);
        for(int owner=0;owner<2;++owner){
            const auto v=report::value(field,statsTab,i,owner);
            hudText(r,owner?680:495,q.y+2,v?std::to_string(*v):"Ẩn",2,160);
        }
    }
    hudText(r,114,412,report::coverage(field),2,566);
    drawUiButton(r,report::close,"Đóng");
}
void drawPrototypeHud(SDL_Renderer* r){
    const auto& t=field.teams[0];
    fill(r,0,0,kWidth,43,{17,33,44,255});
    const std::array<std::string,6> values{{
        std::to_string(field.population(0))+"/"+std::to_string(field.capacity(0)),
        std::to_string(t.stock[0]),std::to_string(t.stock[1]),std::to_string(t.stock[2]),
        std::to_string(t.stock[3]),std::to_string(t.tier)}};
    const char* names[]={"Dân số","Gỗ","Kim loại","Đá","Tiếp tế","Cấp"};
    const Color accents[]={{130,173,212,255},{111,183,127,255},{218,177,80,255},
                           {153,169,178,255},{224,135,112,255},{123,201,181,255}};
    for(int i=0;i<6;++i){
        const int x=22+i*127;
        fill(r,x,5,120,36,{31,50,62,255});
        fill(r,x,5,3,36,accents[i]);hudText(r,x+10,4,names[i],2,105);hudText(r,x+10,18,values[i],3,105);
    }
    drawUiButton(r,ui::mapButton,storedRoot.empty()?"Nhập dữ liệu":"Thư viện dữ liệu",storedRoot.empty());
    fill(r,ui::commandPanel.x,ui::commandPanel.y,ui::commandPanel.w,ui::commandPanel.h,{17,33,44,255});
    for(unsigned i=0;i<ui::pageNames.size();++i)drawUiButton(r,ui::tabRect(i),ui::pageNames[i],static_cast<unsigned>(commandPage)==i);
    auto commands=ui::commands(commandPage);
    for(unsigned i=0;i<commands.count;++i){
        auto rect=ui::actionRect(i,commands.count);
        const auto& c=commands.data[i];const auto price=actionCost(c.action);
        const auto offer=commandOffer(c.action);
        std::string label=c.action==ui::Action::CancelBuild&&pendingCancelSite?"Xác nhận hủy":c.action==ui::Action::Formation?rts::formationButtonLabel(formation):c.action==ui::Action::Pause&&fieldPaused?"Tiếp tục":c.action==ui::Action::Sound?(fieldSounds?"Bật âm thanh":"Tắt âm thanh"):c.label;
        if(c.action==ui::Action::Speed)label=std::string("Tốc độ ")+rts::speedName(fieldSpeed);
        if(c.action==ui::Action::Recall1||c.action==ui::Action::Recall2||c.action==ui::Action::Recall3){
            const auto slot=(static_cast<unsigned>(c.action)-static_cast<unsigned>(ui::Action::Recall1))/2;
            label=rts::groupRecallLabel(slot,rts::ControlGroups::live(field,0,squads.groups[slot]).size());
        }
        if(!offer){drawUiButton(r,rect,label,commandActive(c));continue;}
        const bool ready=offer->result==rts::Result::Ok;
        drawUiButton(r,{rect.x,rect.y,rect.w,20},label,commandActive(c));
        fill(r,rect.x,rect.y+20,rect.w,24,ready?Color{31,67,62,255}:
            offer->result==rts::Result::NoFunds?Color{110,57,48,255}:Color{53,55,65,255});
        const auto smallText=[&](int y,const std::string& value){
            hudText(r,rect.x+4,y,value,1,rect.w-8);
        };
        if(!price.empty())smallText(rect.y+19,price);
        smallText(rect.y+(price.empty()?25:31),offer->detail);
    }
    fill(r,22,46,916,27,{24,43,53,255});
    hudText(r,30,43,rts::missionName(field.mission),2,144);
    hudText(r,180,43,std::string(fieldPaused?"Dừng ":"Thời gian ")+std::to_string(field.elapsed/rts::hz)+"s",2,116);
    hudText(r,302,43,"Chờ "+std::to_string(field.queued(0)),2,96);
    if(t.research!=rts::Research::None)hudText(r,405,43,"NC "+std::to_string((t.researchRemaining+rts::hz-1)/rts::hz)+"s",2,98);
    hudText(r,510,43,"Chọn "+std::to_string(selection.size()),2,104);
    hudText(r,30,59,fieldStatus,2,802);
    hudText(r,846,59,rts::difficultyName(field.difficulty),2,90);
    drawContextHud(r);
    std::string objective=rts::missionGoal(field.mission);
    if(field.mission==rts::Mission::SupplyCrossing)
        objective="Kho "+std::to_string(field.completeDepots())+"/2  Tiếp tế "+std::to_string(t.stock[3])+"/"+std::to_string(rts::supplyGoal);
    else if(field.mission==rts::Mission::HoldRelay)
        objective="Giữ "+std::to_string(std::min<std::uint64_t>(rts::relaySeconds,field.elapsed/rts::hz))+"/"+std::to_string(rts::relaySeconds)+" giây";
    else if(field.mission==rts::Mission::SignalNetwork)
        objective="Đài "+std::to_string(field.controlledSignals())+"/3  Giữ "+std::to_string(field.signalTicks/rts::hz)+"/30s";
    else if(field.mission==rts::Mission::Skirmish)
        objective="Phá căn cứ địch / "+mapCodeLabel(field.mapCode);
    hudText(r,620,43,objective,2,310);
    if(fieldPaused&&!field.result&&!restartPrompt&&!missionMenu&&!guideOpen&&!producerOpen&&!economyOpen&&!armyOpen&&!plannerOpen&&!statsOpen)
        drawUiButton(r,ui::resumeButton,"Tiếp tục trận",true);
    if(placing&&!field.result&&!restartPrompt&&!missionMenu&&!guideOpen&&!producerOpen&&!economyOpen&&!armyOpen&&!plannerOpen&&!statsOpen){
        const auto p=ui::placementPanel;
        fill(r,p.x,p.y,p.w,p.h,{18,33,44,255});
        const auto kind=*placing;
        hudText(r,p.x+8,p.y+5,std::string("Xây ")+rts::spec(kind).name+" / "+costLabel(rts::spec(kind).cost),2,p.w-16);
        const bool visibleSite=placementSite&&seenAt(placementSite->x,placementSite->y,true);
        const bool ready=placementSite&&fui::placementReady(field,selection,kind,*placementSite,visibleSite);
        hudText(r,p.x+8,p.y+20,placementSite?fui::placementMessage(field,selection,kind,*placementSite,visibleSite):"Chạm đất để xem vị trí",2,p.w-16);
        drawUiButton(r,ui::placementConfirm,ready?"Xác nhận đất":"Kiểm tra đất",ready);
        drawUiButton(r,ui::placementCancel,"Hủy");
    }
    if(field.result||restartPrompt){
        fill(r,285,180,390,restartPrompt?157:190,{18,33,44,255});
        fill(r,285,180,390,4,{91,181,164,255});
        if(restartPrompt){
            hudText(r,310,218,confirmLoad?"Tải trận đã lưu":rts::missionName(pendingMission),3);
            auto subtitle=std::string("Thay trận - ")+rts::difficultyName(pendingDifficulty);
            if(pendingMission==rts::Mission::Skirmish)subtitle+=" / "+mapCodeLabel(pendingMapCode);
            hudText(r,310,249,confirmLoad?"Thay trận hiện tại?":subtitle,2,340);
            drawUiButton(r,ui::restartYes,"Xác nhận");
            drawUiButton(r,ui::restartNo,"Hủy");
        }else{
            hudText(r,310,194,field.result>0?"Chiến thắng":"Thất bại",3,340);
            hudText(r,310,226,std::string(rts::missionName(field.mission))+" / "+rts::campaign::timeLabel(field.elapsed),2,340);
            hudText(r,310,250,field.mission==rts::Mission::Skirmish?mapCodeLabel(field.mapCode):
                rts::campaign::status(campaignProgress,field.mission,field.difficulty),2,340);
            drawUiButton(r,ui::restartOffer,"Chơi lại");
            if(field.result>0&&static_cast<unsigned>(field.mission)+1<rts::campaignMissionCount)
                drawUiButton(r,ui::nextMission,"Nhiệm vụ sau");
            else drawUiButton(r,ui::nextMission,"Nhiệm vụ");
            drawUiButton(r,report::review,"Thống kê cuối trận");
        }
    }
    if(missionMenu){
        const auto panel=ui::missionPanel;
        fill(r,panel.x,panel.y,panel.w,panel.h,{15,32,45,255});
        fill(r,panel.x,panel.y,panel.w,4,{83,213,202,255});
        hudText(r,172,62,"Nhiệm vụ - "+std::to_string(campaignProgress.cleared(pendingDifficulty))+"/"+
            std::to_string(rts::campaignMissionCount)+" màn chiến dịch",3,616);
        for(unsigned i=0;i<rts::difficultyCount;++i){
            auto level=static_cast<rts::Difficulty>(i);
            drawUiButton(r,ui::difficultyRect(i),rts::difficultyName(level),level==pendingDifficulty);
        }
        for(unsigned i=0;i<rts::missionCount;++i){
            auto mission=static_cast<rts::Mission>(i);const auto row=ui::missionRow(i);
            fill(r,row.x,row.y,row.w,row.h,mission==field.mission?Color{39,91,88,255}:Color{32,51,64,255});
            const auto board=rts::boardSize(mission);
            const bool skirmish=mission==rts::Mission::Skirmish;
            const auto prefix=skirmish?std::string{}:std::to_string(i+1)+"  ";
            hudText(r,row.x+12,row.y,prefix+rts::missionName(mission)+" / "+
                std::to_string(board.columns)+"×"+std::to_string(board.rows),2,410);
            hudText(r,row.x+12,row.y+16,rts::missionGoal(mission),2,row.w-24);
            hudText(r,row.x+442,row.y,skirmish?mapCodeLabel(pendingMapCode):
                rts::campaign::status(campaignProgress,mission,pendingDifficulty),2,164);
        }
        hudText(r,172,384,"Mã bản đồ",2,176);
        for(unsigned i=0;i<3;++i)
            drawUiButton(r,ui::mapCodeDigit(i),std::to_string(pendingMapCode/ui::mapCodePlaces[i]%10));
        if(!campaignStatus.empty())hudText(r,172,420,campaignStatus,2,616);
        drawUiButton(r,ui::missionCancel,"Hủy");
    }
    if(guideOpen){
        const auto p=ui::guidePanel;
        fill(r,p.x,p.y,p.w,p.h,{15,32,45,255});fill(r,p.x,p.y,p.w,4,{83,213,202,255});
        const auto& page=ui::guidePages[guidePage];
        hudText(r,154,112,page.title,3,520);
        hudText(r,690,112,std::to_string(guidePage+1)+"/"+std::to_string(ui::guidePages.size()),3);
        hudText(r,154,143,"Trận tạm dừng khi mở hướng dẫn",2);
        for(unsigned i=0;i<page.lines.size();++i){
            fill(r,154,166+int(i)*30,4,12,{83,213,202,255});
            hudText(r,170,167+int(i)*30,page.lines[i],2,636);
        }
        if(guidePage>0)drawUiButton(r,ui::guidePrev,"Trang trước");
        if(guidePage+1<ui::guidePages.size())drawUiButton(r,ui::guideNext,"Trang sau");
        drawUiButton(r,ui::guideClose,"Đóng");
    }
    if(producerOpen)drawProducerPanel(r);
    if(economyOpen)drawEconomyPanel(r);
    if(armyOpen)drawArmyPanel(r);
    if(plannerOpen)drawPlannerPanel(r);
    if(statsOpen)drawStatsPanel(r);
}
void diamond(SDL_Renderer* r,int x,int y,int half,int tall,Color c){
    SDL_SetRenderDrawColor(r,c.r,c.g,c.b,c.a);
    for(int row=-tall;row<=tall;++row){
        int w=half*(tall-std::abs(row))/std::max(1,tall);
        SDL_RenderDrawLine(r,x-w,y+row,x+w,y+row);
    }
}
void hpBar(SDL_Renderer* r,int x,int y,int hp,int maximum,int width,Color c){
    fill(r,x-width/2,y,width,3,{25,29,36,255});
    fill(r,x-width/2,y,width*std::clamp(hp,0,maximum)/maximum,3,c);
}
void drawScene(SDL_Renderer* renderer, SDL_Texture* world, int selectedX, int selectedY, int){
    fill(renderer,0,0,kWidth,kHeight,{18,27,35,255});
    updateVision();pruneSelection();
    SDL_Rect viewport{ui::viewport.x,ui::viewport.y,ui::viewport.w,ui::viewport.h};
    fill(renderer,viewport.x,viewport.y,viewport.w,viewport.h,{11,19,27,255});
    bool offscreen=world&&SDL_SetRenderTarget(renderer,world)==0;
    if(offscreen){SDL_SetRenderDrawColor(renderer,11,19,27,255);SDL_RenderClear(renderer);}
    SDL_RenderSetClipRect(renderer,offscreen?nullptr:&viewport);
    auto screen=[](float x,float y){return fieldScreen(x,y);};
    // Static texture details are cached until visible cells, camera or map
    // change. Playback never generates a new map or touches imported art.
    static rts::visual::Mesh terrain,miniTerrain;
    static std::vector<std::uint8_t> cachedExplored,cachedVisible;
    static auto cachedMission=field.mission;
    static auto cachedMapCode=field.mapCode;
    static int cachedX=0,cachedY=0;
    const bool mapChanged=cachedMission!=field.mission||cachedMapCode!=field.mapCode||
        cachedExplored!=explored||cachedVisible!=visible;
    if(terrain.vertices.empty()||mapChanged||cachedX!=cameraX||cachedY!=cameraY){
        cachedMission=field.mission;cachedMapCode=field.mapCode;cachedX=cameraX;cachedY=cameraY;
        cachedExplored=explored;cachedVisible=visible;
        terrain.vertices.clear();terrain.vertices.reserve(std::min(field.board().cells(),1000)*72);
        for(int y=0;y<boardRows();++y)for(int x=0;x<boardColumns();++x){
            auto p=screen(float(x),float(y));
            if(p.x<-64||p.x>kWidth+64||p.y<-64||p.y>kHeight+64)continue;
            rts::visual::tile(terrain,field.mission,x,y,p.x,p.y,seenAt(x,y,false),seenAt(x,y,true),field.mapCode);
        }
    }
    if(!terrain.draw(renderer)){
        // Compatibility fallback if the current renderer rejects geometry.
        for(int y=0;y<boardRows();++y)for(int x=0;x<boardColumns();++x){
            auto p=screen(float(x),float(y));
            Color c=seenAt(x,y,false)?tileColor(x,y):Color{9,14,21,255};
            if(seenAt(x,y,false)&&!seenAt(x,y,true)){c.r/=2;c.g/=2;c.b/=2;}
            diamond(renderer,p.x,p.y,20,10,c);
        }
    }
    auto intersects=[&](SDL_Point p,float half,float height){
        return rts::visual::screenIntersects(p.x,p.y,half,height,
            offscreen?0:viewport.x,offscreen?0:viewport.y,
            offscreen?kWidth:viewport.x+viewport.w,offscreen?kHeight:viewport.y+viewport.h);
    };
    rts::visual::Mesh waterMotion;
    for(int y=0;y<boardRows();++y)for(int x=0;x<boardColumns();++x){
        if(!field.water({x,y})||!seenAt(x,y,true))continue;
        const auto p=screen(float(x),float(y));
        if(intersects(p,20,10))rts::visual::waterGlints(waterMotion,x,y,p.x,p.y,field.elapsed);
    }
    waterMotion.draw(renderer);
    if(field.mission==rts::Mission::SignalNetwork){
        rts::visual::Mesh signals;
        for(unsigned i=0;i<rts::signalCells.size();++i){
            const auto c=rts::signalCells[i];const auto p=screen(c.x,c.y);
            if(!seenAt(c.x,c.y,false)||!intersects(p,20,35))continue;
            const bool shown=seenAt(c.x,c.y,true);
            const auto state=shown?field.knownSignalState(i,[](float x,float y){return seenAt(x,y,true);}):rts::SignalState::Neutral;
            rts::visual::signal(signals,p.x,p.y,state,shown,field.elapsed);
        }
        signals.draw(renderer);
    }
    if(!placing&&field.inside({selectedX,selectedY})){
        auto p=screen(float(selectedX),float(selectedY));
        SDL_SetRenderDrawColor(renderer,230,211,145,255);
        SDL_Point points[]={{p.x,p.y-10},{p.x+20,p.y},{p.x,p.y+10},{p.x-20,p.y},{p.x,p.y-10}};
        SDL_RenderDrawLines(renderer,points,5);
    }
    // Show the known part of each selected unit's path as a tactical overlay.
    for(auto id:selection)if(const auto* u=field.unit(id);u&&u->next<u->route.size()){
        if(u->order==rts::Order::Patrol)SDL_SetRenderDrawColor(renderer,226,185,105,255);
        else SDL_SetRenderDrawColor(renderer,134,196,176,255);
        auto from=screen(u->x,u->y);
        for(std::size_t j=u->next;j<u->route.size();++j){
            const auto c=u->route[j];if(!seenAt(c.x,c.y,false))break;
            auto to=screen(float(c.x),float(c.y));SDL_RenderDrawLine(renderer,from.x,from.y,to.x,to.y);from=to;
        }
    }
    for(auto id:selection)if(const auto* u=field.unit(id);u&&u->order==rts::Order::Patrol){
        for(auto c:{u->goal,u->patrolOther})if(seenAt(c.x,c.y,false)){
            auto p=screen(float(c.x),float(c.y));diamond(renderer,p.x,p.y,7,3,{226,185,105,255});
        }
    }
    for(auto id:selection)if(const auto* u=field.unit(id);u&&u->lastSeenTarget){
        const auto tile=*u->lastSeenTarget;
        if(!seenAt(tile.x,tile.y,false))continue;
        const auto p=screen(tile.x,tile.y);
        diamond(renderer,p.x,p.y,8,4,{220,133,104,255});
    }
    for(auto id:selection)if(const auto* u=field.unit(id);u&&u->order==rts::Order::Escort){
        if(const auto* leader=field.unit(u->target)){
            const auto p=screen(leader->x,leader->y);
            diamond(renderer,p.x,p.y,9,4,{145,215,255,255});
        }
    }
    for(auto id:selection)if(const auto* u=field.unit(id)){
        for(const auto& waypoint:u->waypoints){
            const auto c=waypoint.goal;
            if(!seenAt(c.x,c.y,false))continue;
            const auto p=screen(float(c.x),float(c.y));
            diamond(renderer,p.x,p.y,7,3,waypoint.engage?Color{226,185,105,255}:Color{134,196,176,255});
        }
    }
    if(const auto* b=field.building(selectedBuilding);b&&b->hasRally&&seenAt(b->rally.x,b->rally.y,false)){
        auto from=screen(float(b->cell.x),float(b->cell.y)),to=screen(float(b->rally.x),float(b->rally.y));
        const Color color=b->rallyNode>=0?Color{121,213,159,255}:Color{234,203,109,255};
        SDL_SetRenderDrawColor(renderer,color.r,color.g,color.b,color.a);
        SDL_RenderDrawLine(renderer,from.x,from.y,to.x,to.y);
        diamond(renderer,to.x,to.y,8,4,color);
    }
    struct Item{float depth;int kind;std::size_t n;};
    std::vector<Item> items;
    for(std::size_t i=0;i<field.nodes.size();++i){
        const auto& n=field.nodes[i];if(field.available(int(i))&&!n.garden&&seenAt(n.cell.x,n.cell.y,true)&&intersects(screen(n.cell.x,n.cell.y),30,60))items.push_back({float(n.cell.x+n.cell.y),0,i});
    }
    for(std::size_t i=0;i<field.buildings.size();++i){
        auto& b=field.buildings[i];if(b.hp>0&&(b.owner==0||seenAt(b.cell.x,b.cell.y,true))&&intersects(screen(b.cell.x,b.cell.y),36,80))items.push_back({float(b.cell.x+b.cell.y),1,i});
    }
    for(std::size_t i=0;i<field.units.size();++i){
        auto& u=field.units[i];if(u.hp>0&&(u.owner==0||seenAt(u.x,u.y,true))&&intersects(screen(u.x,u.y),30,54))items.push_back({u.x+u.y,2,i});
    }
    std::stable_sort(items.begin(),items.end(),[](auto& a,auto& b){return a.depth==b.depth?a.kind<b.kind:a.depth<b.depth;});
    const Color resources[]={{107,188,132,255},{230,183,81,255},{155,183,204,255},{225,125,111,255}};
    const Color teams[]={{83,213,202,255},{245,145,79,255}};
    // Batch depth-sorted artwork and health bars into one mesh; if geometry
    // is unsupported, draw the previous simplified sprites in the same order.
    rts::visual::Mesh art;art.vertices.reserve(items.size()*400);
    for(bool fallback:{false,true}){
        auto bar=[&](int x,int y,int hp,int max,int w,Color color){
            if(fallback)hpBar(renderer,x,y,hp,max,w,color);
            else rts::visual::healthBar(art,x,y,hp,max,w,sdlColor(color));
        };
        for(auto item:items){
            if(item.kind==0){
                auto& n=field.nodes[item.n];auto p=screen(float(n.cell.x),float(n.cell.y));
                if(fallback)diamond(renderer,p.x,p.y-10,10,9,resources[n.kind]);
                else rts::visual::node(art,n.kind,p.x,p.y,sdlColor(resources[n.kind]),n.remaining);
                if(int(item.n)==inspectedNode){
                    const SDL_Point mark[]={{p.x,p.y-10},{p.x+20,p.y},{p.x,p.y+10},{p.x-20,p.y},{p.x,p.y-10}};
                    const auto c=resources[n.kind];
                    if(fallback){SDL_SetRenderDrawColor(renderer,c.r,c.g,c.b,255);SDL_RenderDrawLines(renderer,mark,5);}
                    else for(unsigned i=1;i<5;++i)art.line(mark[i-1].x,mark[i-1].y,mark[i].x,mark[i].y,1,sdlColor(c));
                }
            }else if(item.kind==1){
                auto& b=field.buildings[item.n];auto p=screen(float(b.cell.x),float(b.cell.y));
                const auto& spec=rts::spec(b.kind);Color accent=teams[b.owner];
                const bool selected=selectedBuilding==b.id;const int h=b.complete()?rts::visual::buildingHeight(b.kind):32;
                if(fallback){fill(renderer,p.x-13,p.y-h,26,h,{52,75,88,255});fill(renderer,p.x-13,p.y-h,26,4,accent);}
                else rts::visual::building(art,b,p.x,p.y,sdlColor(accent),selected,field.elapsed);
                if(selected||b.hp<spec.hp)bar(p.x,p.y-h-7,b.hp,spec.hp,30,accent);
                if(!b.complete())bar(p.x,p.y+6,b.work,std::max(1,spec.work),30,{232,196,96,255});
                else if(!b.queue.empty())bar(p.x,p.y+6,rts::spec(b.queue.front()).train-b.trainRemaining,rts::spec(b.queue.front()).train,30,{116,195,238,255});
            }else{
                auto& u=field.units[item.n];auto p=screen(u.x,u.y);
                auto c=teams[u.owner];const auto& spec=rts::spec(u.kind);
                if(fallback)diamond(renderer,p.x,p.y-10,9,10,c);
                else{
                    using rts::visual::Facing;using rts::visual::facingFor;
                    Facing facing=Facing::Auto;
                    if(u.flash)if(auto* e=field.lastStrike(u.id))facing=facingFor(e->tx-e->x,e->ty-e->y);
                    bool working=false;
                    if(u.order==rts::Order::Gather&&field.available(u.node)){
                        const auto& n=field.nodes[u.node];working=field.near(u,n.cell);
                        if(working)facing=facingFor(n.cell.x-u.x,n.cell.y-u.y);
                    }else if(u.order==rts::Order::Build||u.order==rts::Order::Repair){
                        if(const auto* b=field.building(u.target);b&&field.near(u,b->cell)){
                            working=u.order==rts::Order::Build?!b->complete():b->hp<rts::spec(b->kind).hp&&field.teams[u.owner].stock[0]>0;
                            if(working)facing=facingFor(b->cell.x-u.x,b->cell.y-u.y);
                        }
                    }
                    rts::visual::unit(art,u,p.x,p.y,sdlColor(c),selected(u.id),field.elapsed,facing,working);
                }
                if(selected(u.id)||u.hp<spec.hp)bar(p.x,p.y-rts::visual::unitHeight(u.kind)-5,u.hp,spec.hp,20,c);
                if(u.cargo>0&&u.cargoKind>=0){
                    if(fallback)fill(renderer,p.x+8,p.y-13,5,5,resources[u.cargoKind]);
                    else art.rect(p.x+8,p.y-13,5,5,sdlColor(resources[u.cargoKind]));
                }
            }
        }
        if(fallback||art.draw(renderer))break;
    }
    if(placing&&placementSite){
        const auto site=*placementSite;auto p=screen(float(site.x),float(site.y));
        const bool ready=fui::placementReady(field,selection,*placing,site,seenAt(site.x,site.y,true));
        SDL_SetRenderDrawColor(renderer,ready?108:244,ready?224:106,ready?159:97,255);
        SDL_Point outer[]={{p.x,p.y-10},{p.x+20,p.y},{p.x,p.y+10},{p.x-20,p.y},{p.x,p.y-10}};
        SDL_Point inner[]={{p.x,p.y-8},{p.x+16,p.y},{p.x,p.y+8},{p.x-16,p.y},{p.x,p.y-8}};
        SDL_RenderDrawLines(renderer,outer,5);SDL_RenderDrawLines(renderer,inner,5);
    }
    // Use the captured impact, not the current location or survival of the
    // target. Both endpoints must still be in visible terrain.
    rts::visual::Mesh feedback;
    for(const auto& e:field.strikes){
        if(!rts::visual::visibleStrike(e,field.elapsed,[](float x,float y){return seenAt(x,y,true);}))continue;
        const auto from=screen(e.x,e.y),to=screen(e.tx,e.ty);
        rts::visual::strikeEffect(feedback,e,field.elapsed,
            rts::visual::p(from.x,from.y),rts::visual::p(to.x,to.y),sdlColor(teams[e.owner]));
    }
    feedback.draw(renderer);
    SDL_RenderSetClipRect(renderer,nullptr);
    if(offscreen){
        SDL_SetRenderTarget(renderer,nullptr);SDL_RenderSetClipRect(renderer,&viewport);
        SDL_Rect dst{int(480-480*zoom),int(285-285*zoom),int(kWidth*zoom),int(kHeight*zoom)};
        SDL_RenderCopy(renderer,world,nullptr,&dst);SDL_RenderSetClipRect(renderer,nullptr);
    }
    // Cache one mesh for all minimap terrain/fog cells. Camera-only panning
    // does not rebuild the minimap; live unit dots are drawn separately.
    fill(renderer,ui::minimap.x,ui::minimap.y,ui::minimap.w,ui::minimap.h,{28,43,49,255});
    const auto mini=fui::minimapRect(field.board());
    auto miniColor=[&](int x,int y){
        Color c=seenAt(x,y,false)?tileColor(x,y):Color{8,10,15,255};
        if(!seenAt(x,y,true)){c.r/=2;c.g/=2;c.b/=2;}
        return c;
    };
    auto tileRects=[&](auto emit){
        for(int y=0;y<boardRows();++y)for(int x=0;x<boardColumns();++x){
            const int l=x*mini.w/boardColumns(),t=y*mini.h/boardRows();
            emit(mini.x+l,mini.y+t,(x+1)*mini.w/boardColumns()-l,(y+1)*mini.h/boardRows()-t,miniColor(x,y));
        }
    };
    if(mapChanged||miniTerrain.vertices.empty()){
        miniTerrain.vertices.clear();miniTerrain.vertices.reserve(field.board().cells()*6);
        tileRects([&](int x,int y,int w,int h,Color c){miniTerrain.rect(x,y,w,h,sdlColor(c));});
    }
    if(!miniTerrain.draw(renderer))tileRects([&](int x,int y,int w,int h,Color c){fill(renderer,x,y,w,h,c);});
    auto dot=[&](float x,float y,Color c){
        const auto p=fui::minimapPoint({x,y},field.board());
        int px=std::clamp(int(p.x)-2,mini.x,mini.x+mini.w-4);
        int py=std::clamp(int(p.y)-2,mini.y,mini.y+mini.h-4);
        fill(renderer,px,py,4,4,c);
    };
    for(auto& b:field.buildings)if(b.hp>0&&(b.owner==0||seenAt(b.cell.x,b.cell.y,true)))dot(b.cell.x,b.cell.y,teams[b.owner]);
    for(auto& u:field.units)if(u.hp>0&&(u.owner==0||seenAt(u.x,u.y,true)))dot(u.x,u.y,teams[u.owner]);
    if(field.mission==rts::Mission::SignalNetwork)for(unsigned i=0;i<rts::signalCells.size();++i){
        const auto c=rts::signalCells[i];const auto color=rts::visual::signalColor(seenAt(c.x,c.y,true)?field.knownSignalState(i,[](float x,float y){return seenAt(x,y,true);}):rts::SignalState::Neutral);
        dot(c.x,c.y,{color.r,color.g,color.b,color.a});
    }
    // Draw the camera's actual projected viewport onto the map, clipped to
    // the map interior (does not expose any hidden resource or entity).
    SDL_Rect miniClip{mini.x,mini.y,mini.w,mini.h};
    SDL_RenderSetClipRect(renderer,&miniClip);
    const auto cv=camera(offscreen);
    const auto v=ui::viewport;
    const std::array<fui::Point,4> corners{{{float(v.x),float(v.y)},{float(v.x+v.w),float(v.y)},
        {float(v.x+v.w),float(v.y+v.h)},{float(v.x),float(v.y+v.h)}}};
    SDL_Point outline[5];
    for(unsigned i=0;i<corners.size();++i){
        auto p=fui::minimapPoint(fui::unproject(cv,corners[i]),field.board());outline[i]={int(std::lround(p.x)),int(std::lround(p.y))};
    }
    outline[4]=outline[0];
    SDL_SetRenderDrawColor(renderer,224,221,163,255);SDL_RenderDrawLines(renderer,outline,5);
    SDL_RenderSetClipRect(renderer,nullptr);
    drawPrototypeHud(renderer);
}

} // namespace

extern "C" int SDL_main(int argc, char** argv) {
    SDL_SetHint(SDL_HINT_RENDER_DRIVER, "opengles2");
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_EVENTS | SDL_INIT_TIMER) != 0) {
        SDL_Log("SDL_Init failed: %s", SDL_GetError());
        return 1;
    }

    SDL_Window* window = SDL_CreateWindow(
        "AOE Android - Trận đấu",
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

    for(int i=1;i<argc;++i)if(std::strcmp(argv[i],"--aoe-device-test")==0){
        const bool passed=rts::deviceTest([](const char* name,bool ok){SDL_Log("AOE_DEVICE_TEST %s %s",name,ok?"PASS":"FAIL");});
        SDL_Log("AOE_DEVICE_TEST FINAL %s",passed?"PASS":"FAIL");
        break;
    }
    bool running = true;
    int selectedX = -1;
    int selectedY = -1;
    int taps = 0;
    rts::SessionClock clock(SDL_GetTicks());
    SDL_Texture* world=SDL_CreateTexture(renderer,SDL_PIXELFORMAT_RGBA8888,SDL_TEXTUREACCESS_TARGET,kWidth,kHeight);
    resetField();
    initSaveSlots();
    std::error_code saveError;
    if(!autoSlot.empty()&&std::filesystem::exists(autoSlot,saveError)){
        if(!loadField(true)){autoSaveEnabled=false;fieldStatus="Bản tự lưu lỗi - có thể tải bản lưu tay";}
    }
    bool dragging=false, pointerDown=false, touchActive=false, pinching=false;
    SDL_FingerID secondFinger=0;
    float firstX=0,firstY=0,secondX=0,secondY=0,pinchDistance=0;
    fui::Camera gestureCamera{};
    fui::Point pinchStart{};
    auto interactiveField=[&]{return !mapBrowser&&!originalExplore&&!inventoryOpen&&!restartPrompt&&!missionMenu&&!guideOpen&&!producerOpen&&!economyOpen&&!armyOpen&&!plannerOpen&&!statsOpen&&!field.result;};
    auto jumpMinimap=[&](int x,int y){
        const auto tile=fui::minimapCell({float(x),float(y)},field.board());
        applyCamera(fui::center(camera(),{float(tile.x),float(tile.y)}));
    };
    SDL_FingerID finger=0;
    int downX=0,downY=0,lastX=0,lastY=0;
    auto tap=[&](int x,int y,bool shift){
        auto hit=[&](ui::Rect rect){return fui::sameTarget(rect,downX,downY,x,y);};
        if(statsOpen){
            if(hit(report::close)){statsOpen=false;clock.rebase(SDL_GetTicks());}
            else for(unsigned i=0;i<report::tabs.size();++i)if(hit(report::tab(i)))statsTab=static_cast<report::Tab>(i);
            return;
        }
        if(plannerOpen){
            const auto& team=field.teams[0];
            if(hit(planner::close)){plannerOpen=false;return;}
            for(unsigned i=0;i<planner::tabNames.size();++i)if(hit(planner::tab(i))){
                plannerView.change(static_cast<planner::Tab>(i));plannerStatus.clear();return;
            }
            if(plannerView.tab==planner::Tab::Research){
                if(hit(planner::cancel)&&plannerView.cancellable(team)){
                    const auto count=rts::Match::researchJobs(team)-plannerView.selected;
                    const auto refund=rts::Match::researchReserved(team,plannerView.selected);
                    const auto result=field.cancelResearch(0,plannerView.selected);
                    tell(result);
                    if(result==rts::Result::Ok){
                        plannerView.selected=planner::noSlot;
                        plannerStatus="Đã hủy "+std::to_string(count)+" lệnh / Hoàn "+costLabel(refund);
                    }else plannerStatus=rts::resultText(result);
                    return;
                }
                for(unsigned i=0;i<4;++i){
                    if(hit(planner::enqueue(i))){
                        const auto kind=static_cast<rts::Research>(i+1);
                        const auto offer=planner::researchButton(field,0,kind);
                        const auto result=field.queueResearch(0,kind);tell(result);
                        plannerStatus=result==rts::Result::Ok?offer.explanation:offers::basic(result).explanation;
                        return;
                    }
                    if(hit(planner::researchRow(i))){
                        plannerStatus=planner::effect(static_cast<rts::Research>(i+1));return;
                    }
                    if(hit(planner::jobRow(i))){plannerView.select(team,i);plannerStatus.clear();return;}
                }
            }else if(plannerView.tab==planner::Tab::Training){
                if(hit(planner::trainScope)){
                    const auto* b=field.building(selectedBuilding);
                    if(b&&b->owner==0&&rts::Match::producer(b->kind))plannerView.preferred=!plannerView.preferred;
                    else plannerView.preferred=false;
                    plannerStatus.clear();return;
                }
                for(unsigned i=0;i<rts::unitSpecs.size();++i)for(unsigned n:{1u,3u})if(hit(planner::trainButton(i,n))){
                    const auto kind=static_cast<rts::UnitKind>(i);
                    const auto placed=field.queueTrainingBatch(0,kind,n,plannerView.preferred?selectedBuilding:0);
                    plannerStatus=planner::batchStatus(placed,n);
                    if(placed.accepted){
                        plannerStatus+=" "+std::string(rts::spec(kind).name)+" / Trả "+costLabel(placed.cost);
                        if(placed.accepted<n)plannerStatus+=" / "+std::string(rts::resultText(placed.limit));
                    }
                    fieldStatus=plannerStatus;cue(placed.accepted?rts::audio::Cue::Accepted:rts::audio::Cue::Rejected);return;
                }
            }else if(plannerView.tab==planner::Tab::Trade){
                for(bool receiving:{false,true})if(int kind=planner::tradeHit(x,y,receiving);kind>=0&&hit(planner::tradeResource(unsigned(kind),receiving))){
                    plannerView.chooseResource(unsigned(kind),receiving);plannerStatus.clear();return;
                }
                const int amount=hit(planner::tradeSmall)?10:hit(planner::tradeLarge)?30:0;
                if(amount){
                    const auto offer=field.tradeOffer(0,plannerView.sell,plannerView.buy,amount);
                    const auto result=field.trade(0,plannerView.sell,plannerView.buy,amount);
                    plannerStatus=result==rts::Result::Ok?"Đã đổi "+std::to_string(offer.paid)+" lấy "+std::to_string(offer.received):planner::tradeStatus(offer);
                    fieldStatus=plannerStatus;cue(result==rts::Result::Ok?rts::audio::Cue::Accepted:rts::audio::Cue::Rejected);
                    return;
                }
            }
            return;
        }
        if(armyOpen){
            if(hit(ui::armyClose))armyOpen=false;
            else if(hit(ui::armyWounded))selectArmy(army::combat(field,0,true));
            else if(hit(ui::armyAll))selectArmy(army::combat(field,0));
            else if(hit(ui::armyRetreat)){
                const auto result=army::retreat(field,0,selection);
                tell(result);armyStatus=result==rts::Result::Ok?"Đã nhận lệnh về căn cứ":rts::resultText(result);
            }
            else if(hit(ui::armyHeal)){
                const auto sent=field.evacuate(0,selection);
                armyStatus=sent?"Đưa "+std::to_string(sent)+" quân bị thương đến trạm y tế":
                    field.hasClinic(0)?"Chọn quân bị thương; cần đường đến trạm":"Xây trạm y tế cấp 2 trước";
                fieldStatus=armyStatus;cue(sent?rts::audio::Cue::Accepted:rts::audio::Cue::Rejected);
            }
            else if(hit(ui::armyDefensive))changeStance(rts::Stance::Defensive);
            else if(hit(ui::armyAssault))changeStance(rts::Stance::Assault);
            else if(hit(ui::armyPassive))changeStance(rts::Stance::Passive);
            else if(int row=ui::armyHit(x,y);row>=0&&hit(ui::armySelect(unsigned(row))))
                selectArmy(army::byKind(field,0,static_cast<rts::UnitKind>(row)));
            return;
        }
        if(economyOpen){
            if(hit(ui::economyClose))economyOpen=false;
            else if(hit(ui::economyIdle)){economyScope=eco::Scope::Idle;economyAll=false;economyStatus.clear();}
            else if(hit(ui::economySelected)){economyScope=eco::Scope::Selected;economyAll=true;economyStatus.clear();}
            else if(hit(ui::economyQuantity)){economyAll=!economyAll;economyStatus.clear();}
            else if(hit(ui::economyAllIdle)){selectIdleWorkers();if(!economyOpen)selectedX=selectedY=-1;}
            else if(int kind=ui::economyHit(x,y);kind>=0&&hit(ui::economyAssign(unsigned(kind))))assignEconomy(unsigned(kind));
            return;
        }
        if(producerOpen){
            const auto ids=offers::producers(field,0);
            const unsigned pages=std::max(1u,unsigned((ids.size()+ui::producersPerPage-1)/ui::producersPerPage));
            if(hit(ui::producerClose))producerOpen=false;
            else if(hit(ui::producerPlan))openPlanner(planner::Tab::Training);
            else if(hit(ui::producerPrev)&&producerPage>0){--producerPage;clearProducerJob();}
            else if(hit(ui::producerNext)&&producerPage+1<pages){++producerPage;clearProducerJob();}
            else if(hit(ui::producerPriority))editProducerJob(true);
            else if(hit(ui::producerCancelJob))editProducerJob(false);
            else if(int row=ui::producerHit(x,y);row>=0){
                const auto i=producerPage*ui::producersPerPage+unsigned(row);
                if(i<ids.size()){
                    const int slot=ui::producerSlotHit(unsigned(row),x,y);
                    if(slot>=0){if(hit(ui::queueSlot(unsigned(row),unsigned(slot))))chooseProducerJob(ids[i],unsigned(slot));}
                    else if(hit(ui::producerName(unsigned(row))))focusProducer(ids[i]);
                }
            }
            return;
        }
        if(guideOpen){
            if(hit(ui::guideClose))guideOpen=false;
            else if(hit(ui::guidePrev)||hit(ui::guideNext))guidePage=ui::guideNavigate(guidePage,x,y);
            return;
        }
        if(missionMenu){
            for(unsigned i=0;i<3;++i)if(hit(ui::mapCodeDigit(i))){
                pendingMapCode=ui::nextMapCodeDigit(pendingMapCode,i);
                return;
            }
            if(hit(ui::missionCancel))missionMenu=false;
            else if(const int level=ui::difficultyHit(x,y);level>=0&&hit(ui::difficultyRect(unsigned(level))))pendingDifficulty=static_cast<rts::Difficulty>(level);
            else if(const int chosen=ui::missionHit(x,y);chosen>=0&&hit(ui::missionRow(unsigned(chosen)))){
                pendingMission=static_cast<rts::Mission>(chosen);missionMenu=false;
                confirmLoad=false;restartPrompt=true;
            }
            return;
        }
        if(restartPrompt){
            if(hit(ui::restartYes)){
                if(confirmLoad){
                    if(loadField(false)){autoSaveEnabled=true;saveField(true);}
                    else{restartPrompt=confirmLoad=false;fieldStatus="Không có trận lưu hợp lệ";}
                }else{
                    const bool changed=field.mission!=pendingMission||field.difficulty!=pendingDifficulty||
                        (pendingMission==rts::Mission::Skirmish&&field.mapCode!=pendingMapCode);
                    resetField(pendingMission,pendingDifficulty,pendingMapCode);
                    if(changed){fieldPaused=true;commandPage=ui::Page::Match;}
                    autoSaveEnabled=true;saveField(true);
                }
                selectedX=selectedY=-1;taps=0;clock.rebase(SDL_GetTicks());
            }
            else if(hit(ui::restartNo))restartPrompt=confirmLoad=false;
            return;
        }
        if(ui::commandPanel.contains(x,y)){
            const int tab=ui::tabHit(x,y);
            if(tab>=0&&hit(ui::tabRect(unsigned(tab)))){pendingCancelSite=0;commandPage=static_cast<ui::Page>(tab);}
            else if(const auto* cmd=ui::actionHit(commandPage,x,y);cmd&&cmd==ui::actionHit(commandPage,downX,downY)){
                commandAction(cmd->action);if(cmd->action==ui::Action::ClearSelection)selectedX=selectedY=-1;if(cmd->action==ui::Action::Pause||cmd->action==ui::Action::Speed||cmd->action==ui::Action::Statistics)clock.rebase(SDL_GetTicks());
            }
            return;
        }
        if(field.result){
            if(hit(ui::restartOffer)){pendingMission=field.mission;pendingDifficulty=field.difficulty;pendingMapCode=field.mapCode;restartPrompt=true;confirmLoad=false;}
            else if(hit(report::review)){commandAction(ui::Action::Statistics);clock.rebase(SDL_GetTicks());}
            else if(hit(ui::nextMission)){
                if(field.result>0&&static_cast<unsigned>(field.mission)+1<rts::campaignMissionCount){
                    pendingMission=static_cast<rts::Mission>(static_cast<unsigned>(field.mission)+1);
                    pendingDifficulty=field.difficulty;
                    restartPrompt=true;confirmLoad=false;
                }else openMissionMenu();
            }
            return;
        }
        if(fieldPaused&&ui::resumeButton.contains(x,y)){
            if(hit(ui::resumeButton)){commandAction(ui::Action::Pause);clock.rebase(SDL_GetTicks());}
            return;
        }
        if(placing&&ui::placementPanel.contains(x,y)){
            if(hit(ui::placementConfirm))confirmPlacement();
            else if(hit(ui::placementCancel))cancelPlacement();
            return;
        }
        if(hit(ui::minimap)){jumpMinimap(x,y);return;}
        if(!fui::worldHit(x,y,bool(placing),fieldPaused)||!fui::worldHit(downX,downY,bool(placing),fieldPaused))return;
        const auto cv=camera(world!=nullptr);
        const auto point=fui::Point{float(x),float(y)};
        const bool append=(waypointMode||shift)&&!selection.empty()&&!placing&&!rallyMode&&!patrolMode&&!escortMode&&!boxSelect;
        if(!placing&&!attackMoveMode&&!patrolMode&&!boxSelect&&!append){
            auto p=fui::unscale(cv,point);
            const auto object=fieldObjectHit(p.x,p.y);
            if(object&&(!rallyMode||(seenAt(object->cell.x,object->cell.y,true)&&field.nodeAt(object->cell)>=0))){
                selectedX=object->cell.x;selectedY=object->cell.y;++taps;commandTile(selectedX,selectedY,object->id);return;
            }
        }
        auto cell=fui::cellAt(cv,point);
        if(field.inside(cell)){selectedX=cell.x;selectedY=cell.y;++taps;commandTile(selectedX,selectedY,0,append);}
    };
    auto begin=[&](int x,int y){
        const auto* c=ui::actionHit(commandPage,x,y);
        if(!c||c->action!=ui::Action::CancelBuild)pendingCancelSite=0;
        pointerDown=true;dragging=false;downX=lastX=x;downY=lastY=y;gestureCamera=camera(world!=nullptr);
    };
    auto motion=[&](int x,int y){
        if(!pointerDown)return;
        if(originalExplore&&downY>=65){exploreX=std::clamp(exploreX+x-lastX,-int(previewMap.width)*20,int(previewMap.height)*20);exploreY=std::clamp(exploreY+y-lastY,-int(previewMap.width+previewMap.height)*10,200);lastX=x;lastY=y;return;}
        if(!dragging&&fui::dragged(downX,downY,x,y)){dragging=true;pendingCancelSite=0;}
        if(!dragging||!interactiveField())return;
        if(ui::minimap.contains(downX,downY)){jumpMinimap(x,y);return;}
        if(!fui::worldHit(downX,downY,bool(placing),fieldPaused))return;
        if(!boxSelect){
            const auto c=fui::pan(gestureCamera,{float(downX),float(downY)},{float(x),float(y)});
            cameraX=c.x;cameraY=c.y;
        }
        lastX=x;lastY=y;
    };
    auto release=[&](int x,int y,bool shift=false){
        if(pointerDown && inventoryOpen){
            auto hit=[&](ui::Rect rect){return rect.contains(downX,downY)&&rect.contains(x,y);};
            if(inventoryPage==InventoryPage::Database){
                const auto* db=activeDatabase();
                if(hit(inventoryBack)||!db){
                    if(datView.detail!=audit::noIndex){datView.detail=audit::noIndex;datView.detailPage=0;}
                    else inventoryPage=InventoryPage::Catalog;
                }else if(datView.detail!=audit::noIndex){
                    if(hit(audit::prev)&&datView.detailPage>0)--datView.detailPage;
                    else if(hit(audit::next)&&datView.detailPage+1<dui::pages(databaseDetailRows(*db),detailPageSize()))++datView.detailPage;
                }else if(int tab=audit::matchingFilter(dui::tabs.size(),downX,downY,x,y);tab>=0)datView.select(static_cast<dui::Tab>(tab));
                else if(datView.tab==dui::Tab::Units&&hit(dui::groupPrev)&&datView.civ>0)datView.group(datView.civ-1);
                else if(datView.tab==dui::Tab::Units&&hit(dui::groupNext)&&datView.civ+1<db->civs.size())datView.group(datView.civ+1);
                else if(hit(audit::prev)&&datView.page>0)--datView.page;
                else if(hit(audit::next)&&datView.page+1<dui::pages(databaseRows(*db),dui::pageSize(datView.tab)))++datView.page;
                else if(datView.tab==dui::Tab::Units||datView.tab==dui::Tab::Techs||datView.tab==dui::Tab::Effects){
                    unsigned count=dui::pageSize(datView.tab);
                    for(unsigned i=0;i<count;++i){
                        auto index=datView.page*count+i;
                        if(index<databaseRows(*db)&&hit(datView.tab==dui::Tab::Units?dui::unitRow(i):audit::row(i))){
                            datView.detail=index;datView.detailPage=0;break;
                        }
                    }
                }
            }else if(inventoryPage==InventoryPage::MapCoverage){
                if(hit(inventoryBack))inventoryOpen=false;
                else if(hit(dui::groupPrev))setCoverage(adjacentDatabase(compareIndex,-1));
                else if(hit(dui::groupNext))setCoverage(adjacentDatabase(compareIndex,1));
                else if(hit(audit::prev)&&coveragePage>0)--coveragePage;
                else if(hit(audit::next)&&coveragePage+1<dui::pages(mapCoverage.types.size(),5))++coveragePage;
            }else if(pagedAudit()){
                if(hit(inventoryBack)){
                    if(inventoryPage==InventoryPage::Maps)inventoryOpen=false;
                    else inventoryPage=inventoryPage==InventoryPage::References?InventoryPage::Catalog:InventoryPage::Files;
                }else if(int filter=audit::matchingFilter(filterCount(),downX,downY,x,y);filter>=0)openAudit(inventoryPage,unsigned(filter));
                else if(hit(audit::prev)&&auditPage>0)--auditPage;
                else if(hit(audit::next)&&auditPage+1<audit::pages(auditRows.size()))++auditPage;
                else if(inventoryPage==InventoryPage::Maps){
                    const int row=audit::matchingRow(downX,downY,x,y);
                    if(row>=0){
                        const auto index=audit::at(auditRows,auditPage,unsigned(row));
                        if(index!=audit::noIndex&&index<originalScenarios.size()){
                            mapIndex=index;loadPreview();inventoryOpen=false;
                        }
                    }
                }
            }else if(inventoryPage!=InventoryPage::Files){
                if(hit(inventoryBack)){stopPreviewAudio();inventoryPage=InventoryPage::Files;}
                else if(inventoryPage==InventoryPage::Catalog){
                    if(hit(databaseButton)&&activeDatabase()){datView={};inventoryPage=InventoryPage::Database;}
                    else if(hit(referenceButton)&&dbIndex<dataInventory.databases.size()&&!dataInventory.databases[dbIndex].references.empty())openAudit(InventoryPage::References);
                    else if(hit(wavPrev)&&dbIndex>0)--dbIndex;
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
            else if(hit(auditButton)&&inventoryReady){stopPreviewAudio();openAudit(InventoryPage::FileAudit);}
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
            switch(libui::hit(libraryState(),downX,downY,x,y)){
                case libui::Action::Import:stopPreviewAudio();openImporter();break;
                case libui::Action::Files:inventoryOpen=true;inventoryPage=InventoryPage::Files;break;
                case libui::Action::CompareMap:setCoverage(adjacentDatabase(audit::noIndex,1));inventoryOpen=true;inventoryPage=InventoryPage::MapCoverage;break;
                case libui::Action::BrowseMaps:inventoryOpen=true;openAudit(InventoryPage::Maps);break;
                case libui::Action::Standalone:mapIndex=0;loadPreview();break;
                case libui::Action::Campaign:mapIndex=dataInventory.standaloneMaps;loadPreview();break;
                case libui::Action::Play:mapBrowser=false;break;
                case libui::Action::Explore:originalExplore=true;mapBrowser=false;exploreX=exploreY=0;break;
                case libui::Action::View:isoPreview=!isoPreview;break;
                case libui::Action::Previous:--mapIndex;loadPreview();break;
                case libui::Action::Next:++mapIndex;loadPreview();break;
                case libui::Action::Rescan:requestInventoryScan(storedRoot);break;
                default:break;
            }
            pointerDown=dragging=false;return;
        }
        if(pointerDown && !dragging && !fui::dragged(downX,downY,x,y) && !missionMenu && !guideOpen && !producerOpen&&!economyOpen&&!armyOpen&&!plannerOpen&&!statsOpen && !restartPrompt && fui::sameTarget(ui::mapButton,downX,downY,x,y)){pendingCancelSite=0;saveField(true);stopFieldAudio();mapBrowser=true;if(!transfer.busy())loadPreview();pointerDown=dragging=false;return;}
        if(pointerDown){
            motion(x,y);
            if(dragging&&boxSelect&&interactiveField()&&fui::worldHit(downX,downY,bool(placing),fieldPaused)){
                selection=fui::boxUnits(field,camera(world!=nullptr),{float(downX),float(downY)},{float(x),float(y)},fieldPaused);
                selectedBuilding=0;rallyMode=false;
                boxSelect=false;fieldStatus=selection.empty()?"Chưa chọn đơn vị":"Đã chọn nhóm";
            }else if(!dragging)tap(x,y,shift);
        }
        pointerDown=false;dragging=false;
    };
    while (running) {
        SDL_Event event;
        while(SDL_PollEvent(&event)){
            if(event.type==SDL_RENDER_DEVICE_RESET)hudFont.clear();
            // Handle lifecycle before input, even while the app is suspended.
            // SDL on Android emits both focus and app events; resume requires
            // all active suspension reasons to be cleared.
            std::optional<rts::SessionEvent> lifecycle;
            if(event.type==SDL_APP_WILLENTERBACKGROUND||event.type==SDL_APP_DIDENTERBACKGROUND)
                lifecycle=rts::SessionEvent::Background;
            else if(event.type==SDL_APP_DIDENTERFOREGROUND)
                lifecycle=rts::SessionEvent::Foreground;
            else if(event.type==SDL_WINDOWEVENT){
                if(event.window.event==SDL_WINDOWEVENT_FOCUS_LOST)lifecycle=rts::SessionEvent::FocusLost;
                else if(event.window.event==SDL_WINDOWEVENT_FOCUS_GAINED)lifecycle=rts::SessionEvent::FocusGained;
            }
            if(lifecycle){
                if(clock.lifecycle(*lifecycle,SDL_GetTicks())){
                    stopPreviewAudio();stopFieldAudio();saveField(true);
                }
                pendingCancelSite=0;pointerDown=dragging=touchActive=pinching=false;
                continue;
            }
            if(event.type==SDL_QUIT){running=false;continue;}
            if(clock.suspended())continue; // discard stale touches/keys while away
            if(event.type==SDL_FINGERDOWN && !touchActive){
                touchActive=true;finger=event.tfinger.fingerId;
                firstX=event.tfinger.x*kWidth;firstY=event.tfinger.y*kHeight;
                begin(int(event.tfinger.x*kWidth),int(event.tfinger.y*kHeight));
            }else if(event.type==SDL_FINGERDOWN && touchActive && !pinching && world && interactiveField() && event.tfinger.fingerId!=finger){
                const float x=event.tfinger.x*kWidth,y=event.tfinger.y*kHeight;
                if(!fui::worldHit(int(firstX),int(firstY),bool(placing),fieldPaused)||!fui::worldHit(int(x),int(y),bool(placing),fieldPaused))continue;
                secondFinger=event.tfinger.fingerId;secondX=x;secondY=y;
                pinchDistance=std::max(10.f,std::hypot(firstX-secondX,firstY-secondY));pinching=true;pointerDown=false;dragging=false;
                pinchStart={(firstX+secondX)/2,(firstY+secondY)/2};gestureCamera=camera();
            }else if(event.type==SDL_FINGERMOTION && pinching){
                if(event.tfinger.fingerId==finger){firstX=event.tfinger.x*kWidth;firstY=event.tfinger.y*kHeight;}
                else if(event.tfinger.fingerId==secondFinger){secondX=event.tfinger.x*kWidth;secondY=event.tfinger.y*kHeight;}
                else continue;
                float d=std::hypot(firstX-secondX,firstY-secondY);
                if(d>10)applyCamera(fui::pinch(gestureCamera,pinchStart,{(firstX+secondX)/2,(firstY+secondY)/2},d/pinchDistance));
            }else if(event.type==SDL_FINGERUP && pinching && (event.tfinger.fingerId==finger||event.tfinger.fingerId==secondFinger)){
                pinching=false;pointerDown=false;
                if(event.tfinger.fingerId==finger){finger=secondFinger;firstX=secondX;firstY=secondY;}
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
                release(event.button.x,event.button.y,(SDL_GetModState()&KMOD_SHIFT)!=0);
            }else if(event.type==SDL_KEYDOWN){
                if(statsOpen){
                    if(event.key.keysym.sym==SDLK_ESCAPE){statsOpen=false;clock.rebase(SDL_GetTicks());}
                    continue;
                }
                if(plannerOpen){
                    if(event.key.keysym.sym==SDLK_ESCAPE)plannerOpen=false;
                    continue;
                }
                if(armyOpen){
                    if(event.key.keysym.sym==SDLK_ESCAPE)armyOpen=false;
                    continue;
                }
                if(economyOpen){
                    if(event.key.keysym.sym==SDLK_ESCAPE)economyOpen=false;
                    continue;
                }
                if(producerOpen){
                    if(event.key.keysym.sym==SDLK_ESCAPE)producerOpen=false;
                    continue;
                }
                if(guideOpen){
                    if(event.key.keysym.sym==SDLK_ESCAPE)guideOpen=false;
                    else if(event.key.keysym.sym==SDLK_LEFT&&guidePage>0)--guidePage;
                    else if(event.key.keysym.sym==SDLK_RIGHT&&guidePage+1<ui::guidePages.size())++guidePage;
                    continue;
                }
                if(!mapBrowser&&!originalExplore&&!inventoryOpen&&!restartPrompt&&!missionMenu&&!guideOpen&&!producerOpen&&!economyOpen&&!armyOpen&&!plannerOpen&&!statsOpen&&!field.result){
                    if(event.key.keysym.sym>=SDLK_1&&event.key.keysym.sym<=SDLK_3&&!event.key.repeat)
                        groupCommand(unsigned(event.key.keysym.sym-SDLK_1),(event.key.keysym.mod&KMOD_CTRL)!=0);
                    else if(event.key.keysym.sym==SDLK_SPACE&&!event.key.repeat){commandAction(ui::Action::Pause);clock.rebase(SDL_GetTicks());}
                    else if(event.key.keysym.sym==SDLK_ESCAPE){
                        pendingCancelSite=0;if(placing)cancelPlacement();
                        else {boxSelect=attackMoveMode=patrolMode=waypointMode=escortMode=rallyMode=false;fieldStatus="Đã hủy chọn mục tiêu";}
                    }
                }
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
        bool revealLibrary=false,receivedPath=false;
        const bool wasCopying=transfer.busy();
        {
            std::lock_guard<std::mutex> lock(g_importMutex);
            if(g_progressPending){transfer=g_pendingProgress;g_progressPending=false;}
            if (g_importPending) {
                importPath = g_pendingImportPath;
                revealLibrary=g_revealLibrary;receivedPath=true;
                g_importPending = false;
            }
        }
        if(!wasCopying&&transfer.busy()&&(mapBrowser||inventoryOpen||originalExplore)){
            stopPreviewAudio();mapBrowser=true;inventoryOpen=originalExplore=false;
            pointerDown=dragging=pinching=false;
        }
        if (receivedPath) {
            requestInventoryScan(importPath);
            resourceDiagnostics={};
            if(inventoryOpen){inventoryOpen=false;mapBrowser=true;}
            if(revealLibrary&&!mapBrowser){
                saveField(true);stopFieldAudio();mapBrowser=true;guideOpen=missionMenu=producerOpen=economyOpen=armyOpen=plannerOpen=statsOpen=restartPrompt=false;pendingCancelSite=0;inspectedNode=-1;
                pointerDown=dragging=pinching=false;
            }
        }
        pollInventoryScan();
        if((mapBrowser||inventoryOpen)&&inventoryReady&&!transfer.busy()&&!pendingResourceRoot.empty()){
            auto root=std::move(pendingResourceRoot);pendingResourceRoot.clear();
            loadImportedSprite(renderer,root);
        }

        // Clear the complete drawable before drawing inside SDL's 16:9 logical
        // viewport. Without this, letterbox regions on taller displays can show
        // uninitialized/stale buffer contents (static noise and repeated strips).
        SDL_SetRenderDrawColor(renderer, 24, 29, 27, 255);
        SDL_RenderClear(renderer);
        const Uint32 now=SDL_GetTicks();
        // Browsing/overlays and manual pause block time without altering
        // the OS suspension flags. No accumulated background time is replayed.
        clock.frame(now,mapBrowser||originalExplore||inventoryOpen||fieldPaused||restartPrompt||missionMenu||guideOpen||producerOpen||economyOpen||armyOpen||plannerOpen||statsOpen||field.result,fieldSpeed);
        while(!field.result&&clock.consume(rts::step)){
            field.tick();
            if(field.result){cue(field.result>0?rts::audio::Cue::Victory:rts::audio::Cue::Defeat);saveField(true);}
            else{
                if(field.events&rts::Completed)cue(rts::audio::Cue::Completed);
                else if(field.events&rts::Strike){
                    using rts::audio::Cue;
                    Cue sound=Cue::Strike;
                    int priority=-1;
                    for(const auto& e:field.strikes)if(e.owner==0&&e.tick==field.elapsed){
                        const int rank=e.kind==rts::StrikeKind::Siege?3:e.kind==rts::StrikeKind::Tower?2:e.kind==rts::StrikeKind::Arrow?1:0;
                        if(rank<=priority)continue;
                        priority=rank;
                        sound=rank==3?Cue::Siege:rank==2?Cue::Tower:rank==1?Cue::Arrow:Cue::Melee;
                    }
                    cue(sound);
                }
                if(field.elapsed%(30*rts::hz)==0)saveField(true);
            }
        }
        if(inventoryOpen){
            switch(inventoryPage){
                case InventoryPage::FileAudit:case InventoryPage::References:case InventoryPage::Maps:drawAuditScreen(renderer);break;
                case InventoryPage::Catalog:drawCatalogScreen(renderer);break;
                case InventoryPage::Database:drawDatabaseScreen(renderer);break;
                case InventoryPage::MapCoverage:drawCoverageScreen(renderer);break;
                case InventoryPage::Midi:drawMidiScreen(renderer);break;
                case InventoryPage::Scripts:drawScriptScreen(renderer);break;
                default:drawInventoryScreen(renderer);break;
            }
        }else if(originalExplore)drawOriginalExplore(renderer);else if(mapBrowser)drawMapBrowser(renderer);else drawScene(renderer, world, selectedX, selectedY, taps);
        if(pointerDown&&dragging&&boxSelect&&interactiveField()&&fui::worldHit(downX,downY,bool(placing),fieldPaused)){
            SDL_Rect rect{std::min(downX,lastX),std::min(downY,lastY),std::abs(lastX-downX),std::abs(lastY-downY)};
            SDL_Rect clip{ui::viewport.x,ui::viewport.y,ui::viewport.w,ui::viewport.h};SDL_RenderSetClipRect(renderer,&clip);
            SDL_SetRenderDrawColor(renderer,245,220,139,255);SDL_RenderDrawRect(renderer,&rect);SDL_RenderSetClipRect(renderer,nullptr);
        }
        // Diagnostic sprite is not part of the playable map.
        SDL_RenderPresent(renderer);
        SDL_Delay(16);
    }

    saveField(true);stopFieldAudio();stopPreviewAudio();
    if(inventoryJob.valid())inventoryJob.wait();
    if (g_importedSprite) SDL_DestroyTexture(g_importedSprite);
    if (previewTexture) SDL_DestroyTexture(previewTexture);
    for(auto& tiles:g_terrain){for(auto* tex:tiles)SDL_DestroyTexture(tex);tiles.clear();}
    g_importedSprite=nullptr;
    clearSprites();
    if(world)SDL_DestroyTexture(world);
    hudFont.clear();
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return 0;
}

extern "C" JNIEXPORT void JNICALL
Java_com_batpham_aoe_MainActivity_nativeGameDataImported(
        JNIEnv* env, jclass, jstring path,jint revealLibrary) {
    if (!path) return;
    const char* chars = env->GetStringUTFChars(path, nullptr);
    if (!chars) return;
    {
        std::lock_guard<std::mutex> lock(g_importMutex);
        g_pendingImportPath.assign(chars);
        g_revealLibrary=revealLibrary!=0;
        g_importPending = true;
    }
    env->ReleaseStringUTFChars(path, chars);
}

extern "C" JNIEXPORT void JNICALL
Java_com_batpham_aoe_MainActivity_nativeImportProgress(JNIEnv*,jclass,jint phase,jlong bytes,jint files){
    if(phase<0||phase>4||bytes<0||files<0)return;
    std::lock_guard<std::mutex> lock(g_importMutex);
    g_pendingProgress={static_cast<libui::TransferPhase>(phase),static_cast<std::uint64_t>(bytes),static_cast<unsigned>(files)};
    g_progressPending=true;
}

#ifdef __ANDROID__
// Java media callbacks may arrive on the UI thread after a stop or reimport.
extern "C" JNIEXPORT void JNICALL
Java_com_batpham_aoe_MainActivity_nativeMidiPreviewState(JNIEnv*,jclass,jlong token,jint state){
    updateMidiState(static_cast<std::int64_t>(token),static_cast<int>(state));
}
#endif
