#pragma once
#include "rts_match.h"
#include <string>

namespace aoe::rts::command_ui {
// Read-only offers reuse the same engine rules as command submission.
struct Offer {
    Result result=Result::Ok;
    std::string detail;
    std::string explanation;
};
inline Offer basic(Result result){
    switch(result){
        case Result::Ok:return {result,"Sẵn sàng","Sẵn sàng"};
        case Result::NoFunds:return {result,"Thiếu tài nguyên","Không đủ tài nguyên"};
        case Result::NoCapacity:return {result,"Hết chỗ dân","Hết chỗ cho dân số, hãy xây nhà ở"};
        case Result::NeedsTier:return {result,"Cần nâng cấp","Nghiên cứu cấp tiếp theo trước"};
        case Result::QueueFull:return {result,"Hàng đợi đầy","Hàng đợi sản xuất đã đầy"};
        case Result::NoProducer:return {result,"Thiếu công trình","Chưa có công trình sản xuất hoàn chỉnh"};
        case Result::NoSelection:return {result,"Chọn công nhân","Chọn công nhân trước"};
        default:return {result,"Chưa thể dùng",resultText(result)};
    }
}
inline Offer construction(const Match& m,int owner,const std::vector<Id>& selection,BuildingKind kind){
    for(auto id:selection)if(const auto* u=m.unit(id);u&&u->owner==owner&&u->kind==UnitKind::Crew){
        auto result=basic(m.constructionPrerequisites(owner,kind));
        if(result.result==Result::NeedsTier)result.detail="Cần cấp "+std::to_string(spec(kind).tier);
        return result;
    }
    return basic(Result::NoSelection);
}
inline Offer training(const Match& m,int owner,UnitKind kind,Id producer){
    const auto check=m.trainingOffer(owner,kind,producer);
    auto info=basic(check.result);
    if(check.result==Result::Ok){
        const auto* b=m.building(check.producer);
        info.detail="Chờ "+std::to_string(b->queue.size())+"/3";
        info.explanation=std::string("Đã xếp hàng tại ")+spec(b->kind).name;
    }else if(check.result==Result::NoProducer){
        auto name=std::string(spec(spec(kind).producer).name);
        if(producer){
            const auto* b=m.building(producer);
            if(b&&b->owner==owner&&b->kind==spec(kind).producer)
                info={check.result,"Chưa xây xong","Hoàn thành "+name+" trước"};
            else info={check.result,"Sai công trình","Chọn "+name+" để đào tạo "+spec(kind).name};
        }else info={check.result,"Cần "+name,"Xây "+name+" trước"};
    }else if(check.result==Result::NeedsTier)info.detail="Cần cấp "+std::to_string(spec(kind).tier);
    return info;
}
inline Offer research(const Match& m,int owner,Research kind){
    const auto& t=m.teams[owner];
    auto result=basic(m.researchCheck(owner,kind));
    if(t.research!=Research::None){
        if(t.research==kind)return {result.result,"Đang nghiên cứu","Nghiên cứu đang tiến hành"};
        return {result.result,"Chờ nghiên cứu","Chờ nghiên cứu hiện tại hoàn thành"};
    }
    if(kind==Research::Tier&&t.tier>=3)return {result.result,"Cấp tối đa","Đã đạt cấp cao nhất"};
    if(kind!=Research::None&&kind!=Research::Tier&&result.result==Result::NeedsTier&&t.tier>=3)
        return {result.result,"Mức tối đa","Đã đạt mức cao nhất"};
    return result;
}
inline Offer rally(const Match& m,int owner,Id producer,bool clearing=false){
    const auto check=m.rallyCheck(owner,producer);
    if(check!=Result::Ok)return {check,"Chọn công trình","Chọn công trình sản xuất đã hoàn thành"};
    const auto& b=*m.building(producer);
    if(clearing){
        if(!b.hasRally)return {Result::Invalid,"Chưa đặt cờ","Chưa có điểm tập kết"};
        return {Result::Ok,"Gỡ cờ","Bỏ điểm tập kết"};
    }
    return {Result::Ok,b.rallyNode>=0?"Thu thập":b.hasRally?"Đã đặt tập kết":"Sẵn sàng",
        b.kind==BuildingKind::Core?"Chạm đất hoặc nguồn tài nguyên":"Chạm điểm tập kết"};
}
inline Offer cancel(const Match& m,int owner,Id producer){
    const auto* b=m.building(producer);
    if(!b||b->owner!=owner||!b->complete()||!Match::producer(b->kind))
        return {Result::Invalid,"Chọn công trình","Chọn công trình sản xuất hoàn chỉnh"};
    if(b->queue.empty())return {Result::Invalid,"Hàng đợi trống","Không có lệnh để hủy"};
    return {Result::Ok,"Hoàn tài nguyên","Hủy lệnh cuối"};
}
inline std::string productionStatus(const Match& m,const Building& b){
    switch(m.productionState(b)){
        case ProductionState::Training:return "Còn "+std::to_string((b.trainRemaining+hz-1)/hz)+" giây";
        case ProductionState::NoCapacity:return "Hết chỗ dân";
        case ProductionState::ExitBlocked:return "Tắc lối ra";
        case ProductionState::Ready:return "Chờ xuất quân";
        case ProductionState::Unfinished:return "Chưa xây xong";
        default:return "Hàng đợi trống";
    }
}
inline std::string jobStatus(const Match& m,const Building& b,std::size_t slot){
    if(slot>=b.queue.size())return b.complete()?"Chưa có lệnh":"Chưa xây xong";
    if(slot==0)return productionStatus(m,b);
    const auto state=m.productionState(b);
    if(state==ProductionState::NoCapacity||state==ProductionState::ExitBlocked)return "Chờ lệnh trước";
    int ticks=b.trainRemaining;
    for(std::size_t i=1;i<slot;++i)ticks+=spec(b.queue[i]).train;
    return ticks>0?"Chờ khoảng "+std::to_string((ticks+hz-1)/hz)+" giây":"Chờ lượt";
}
inline std::vector<Id> producers(const Match& m,int owner){
    std::vector<Id> ids;
    for(const auto& b:m.buildings)if(b.hp>0&&b.owner==owner&&Match::producer(b.kind))ids.push_back(b.id);
    std::sort(ids.begin(),ids.end());
    return ids;
}
inline std::string jobLabel(const Building& b,std::size_t slot){
    if(slot>=b.queue.size())return "Trống";
    std::string label=spec(b.queue[slot]).name;
    if(slot==0)label+=b.trainRemaining>0?" "+std::to_string((b.trainRemaining+hz-1)/hz)+" giây":" Chờ";
    return label;
}
}
