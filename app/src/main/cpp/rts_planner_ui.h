#pragma once
#include "rts_match.h"
#include "prototype_ui.h"
#include "rts_command_ui.h"

namespace aoe::rts::planner_ui {
using prototype_ui::Rect;
enum class Tab { Research, Training, Budget, Trade };
inline constexpr std::array<const char*,4> tabNames{"Nghiên cứu","Huấn luyện","Ngân sách","Trao đổi"};
inline constexpr Rect panel{64,70,832,378},close{744,404,132,32},cancel{504,350,372,35};
inline constexpr Rect trainScope{620,142,256,30};
inline constexpr Rect tab(unsigned i){return {84+198*int(i),108,186,32};}
inline constexpr Rect researchRow(unsigned i){return {84,163+46*int(i),382,42};}
inline constexpr Rect enqueue(unsigned i){return {366,researchRow(i).y+4,94,34};}
inline constexpr Rect jobRow(unsigned i){return {494,163+46*int(i),382,42};}
inline constexpr Rect trainRow(unsigned i){return {84,176+36*int(i),792,34};}
inline constexpr Rect trainButton(unsigned i,unsigned n){return {n==1?570:723,trainRow(i).y+2,n==1?145:149,30};}
inline constexpr Rect budgetRow(unsigned i){return {84,193+43*int(i),792,39};}
inline constexpr Rect tradeResource(unsigned i,bool receiving){return {84+198*int(i),receiving?247:174,186,42};}
inline constexpr Rect tradeSmall{84,326,382,44},tradeLarge{494,326,382,44};
inline constexpr int tradeHit(int x,int y,bool receiving){
    for(unsigned i=0;i<4;++i)if(tradeResource(i,receiving).contains(x,y))return int(i);
    return -1;
}
inline constexpr std::size_t noSlot=std::size_t(-1);
struct View {
    Tab tab=Tab::Research;
    std::size_t selected=noSlot;
    bool preferred=false;
    unsigned sell=0,buy=3;
    void chooseResource(unsigned kind,bool receiving){if(kind>=4)return;if(receiving)buy=kind;else sell=kind;}
    void change(Tab value){tab=value;selected=noSlot;}
    void select(const Team& team,std::size_t slot){selected=slot<Match::researchJobs(team)?slot:noSlot;}
    bool cancellable(const Team& team)const{return selected<Match::researchJobs(team);}
};
inline constexpr const char* effect(Research kind){
    switch(kind){
        case Research::Tier:return "Hoàn thành để mở khóa công trình, đơn vị và mức nghiên cứu";
        case Research::Power:return "+2 sát thương đơn vị, +1 sát thương tháp mỗi mức";
        case Research::Armor:return "Đơn vị nhận ít hơn 1 sát thương mỗi mức (tối thiểu 1)";
        case Research::Logistics:return "Thu thập nhanh hơn 2 nhịp mỗi mức (tối thiểu 4 nhịp)";
        default:return "";
    }
}
inline command_ui::Offer researchButton(const Match& m,int owner,Research kind){
    auto offer=m.researchOffer(owner,kind);
    if(offer.result==Result::Ok){
        return {Result::Ok,offer.waitTicks?"Chờ "+std::to_string((offer.waitTicks+hz-1)/hz)+" giây":"Bắt đầu",
            std::string(researchName(kind))+" mức "+std::to_string(offer.targetLevel)+" đã xếp"};
    }
    if(offer.result==Result::QueueFull)return {offer.result,"Hàng đợi 4/4","Hàng đợi nghiên cứu đã đầy"};
    if(offer.result==Result::NeedsTier)return {offer.result,offer.targetLevel>3?"Mức tối đa":"Cần nâng cấp",offer.targetLevel>3?"Đã lập kế hoạch mức tối đa":"Cần xếp nâng cấp cấp trước"};
    if(offer.result==Result::Invalid&&kind==Research::Tier&&offer.targetLevel>3)return {offer.result,"Cấp tối đa","Đã lập kế hoạch cấp tối đa"};
    return command_ui::basic(offer.result);
}
inline std::string tradeStatus(const Match::TradeOffer& offer){
    if(offer.result==Result::CoolingDown)return "Chờ "+std::to_string((offer.wait+hz-1)/hz)+" giây";
    if(offer.result==Result::NoProducer)return "Xây trạm đổi";
    if(offer.result==Result::Ok)return "Sẵn sàng";
    return resultText(offer.result);
}
inline std::string batchStatus(const Match::BatchOffer& offer,unsigned requested){
    if(!offer.accepted)return resultText(offer.limit);
    return "Xếp "+std::to_string(offer.accepted)+"/"+std::to_string(requested);
}
struct Budget {Stock available{},training{},research{},paid{};};
inline Budget budget(const Match& match,int owner){
    Budget b;
    if(owner<0||owner>=2)return b;
    b.available=match.teams[owner].stock;
    b.training=match.trainingReserved(owner);b.research=Match::researchReserved(match.teams[owner]);
    for(unsigned i=0;i<4;++i)b.paid[i]=b.training[i]+b.research[i];
    return b;
}
}
