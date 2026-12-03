#include "rts_command_ui.h"
#include <cassert>
#include <iostream>
using namespace aoe::rts;
namespace u=command_ui;

static void trainCompare(const Match& original,UnitKind kind,Id selected,Result expected){
    auto m=original;auto before=m.teams[0].stock;const int queued=m.queued(0);
    const auto offer=m.trainingOffer(0,kind,selected);const auto label=u::training(m,0,kind,selected);
    assert(offer.result==expected&&label.result==expected&&m.teams[0].stock==before&&m.queued(0)==queued);
    assert(m.queueUnit(0,kind,selected)==expected);
    if(expected==Result::Ok){
        assert(offer.producer&&m.queued(0)==queued+1);
        assert(m.building(offer.producer)->queue.back()==kind);
        for(unsigned i=0;i<4;++i)assert(m.teams[0].stock[i]==before[i]-spec(kind).cost[i]);
    }else assert(!offer.producer&&m.teams[0].stock==before&&m.queued(0)==queued);
}
static void training(){
    Match m;const auto core=m.core(0);
    trainCompare(m,UnitKind::Crew,0,Result::Ok);
    trainCompare(m,UnitKind::Crew,core,Result::Ok);
    trainCompare(m,UnitKind::Guard,0,Result::NoProducer);
    trainCompare(m,UnitKind::Guard,core,Result::NoProducer);
    assert(u::training(m,0,UnitKind::Guard,core).detail=="Sai công trình");
    trainCompare(m,UnitKind::Rover,0,Result::NeedsTier);
    assert(m.queueUnit(0,UnitKind::Crew)==Result::Ok);
    trainCompare(m,UnitKind::Crew,0,Result::NoCapacity);
    m.addBuilding(0,BuildingKind::Habitat,{3,9},true);
    auto yard=m.addBuilding(0,BuildingKind::Yard,{6,6},false);
    trainCompare(m,UnitKind::Guard,yard,Result::NoProducer);
    assert(u::training(m,0,UnitKind::Guard,yard).detail=="Chưa xây xong");
    m.building(yard)->work=spec(BuildingKind::Yard).work;
    m.teams[0].stock={500,500,500,500};
    auto yard2=m.addBuilding(0,BuildingKind::Yard,{7,6},true);
    assert(m.trainingOffer(0,UnitKind::Guard).producer==yard);
    assert(m.queueUnit(0,UnitKind::Guard,yard)==Result::Ok);
    assert(m.trainingOffer(0,UnitKind::Guard).producer==yard2);
    trainCompare(m,UnitKind::Guard,yard,Result::Ok);
    m.addBuilding(0,BuildingKind::Habitat,{5,9},true);
    assert(m.queueUnit(0,UnitKind::Ranger,yard)==Result::Ok);
    assert(m.queueUnit(0,UnitKind::Guard,yard)==Result::Ok);
    trainCompare(m,UnitKind::Guard,yard,Result::QueueFull);
    trainCompare(m,UnitKind::Guard,0,Result::Ok);
    assert(u::jobLabel(*m.building(yard),0)=="Bộ binh 7 giây");
    assert(u::jobLabel(*m.building(yard),1)=="Xạ thủ");
    assert(u::jobLabel(*m.building(yard),2)=="Bộ binh");
    assert(u::jobLabel(*m.building(yard),3)=="Trống");
    m.building(yard)->trainRemaining=0;
    assert(u::jobLabel(*m.building(yard),0)=="Bộ binh Chờ");
    assert(u::cancel(m,0,yard).result==Result::Ok);
    assert(m.cancelLast(0,yard)==Result::Ok&&u::jobLabel(*m.building(yard),2)=="Trống");
    auto ids=u::producers(m,0);assert(ids==std::vector<Id>({core,yard,yard2}));
    m.building(yard2)->hp=0;assert(u::producers(m,0)==std::vector<Id>({core,yard}));
    assert(u::rally(m,0,yard).result==Result::Ok&&u::rally(m,0,m.core(1)).result==Result::NoProducer);
    m.teams[0].stock={0,0,0,0};trainCompare(m,UnitKind::Guard,yard,Result::NoFunds);
}
static void research(){
    Match m;m.teams[0].stock={500,500,500,500};
    for(auto kind:{Research::Tier,Research::Power,Research::Armor,Research::Logistics}){
        Match check=m;const auto cost=check.researchCost(0,kind);auto before=check.teams[0].stock;
        assert(u::research(check,0,kind).result==Result::Ok&&check.teams[0].stock==before);
        assert(check.startResearch(0,kind)==Result::Ok);
        for(unsigned i=0;i<4;++i)assert(check.teams[0].stock[i]==before[i]-cost[i]);
        assert(u::research(check,0,kind).detail=="Đang nghiên cứu");
        assert(u::research(check,0,kind==Research::Tier?Research::Armor:Research::Tier).detail=="Chờ nghiên cứu");
    }
    m.teams[0].armor=1;assert(u::research(m,0,Research::Armor).result==Result::NeedsTier);
    m.teams[0].tier=m.teams[0].armor=3;
    assert(u::research(m,0,Research::Tier).detail=="Cấp tối đa");
    assert(u::research(m,0,Research::Armor).detail=="Mức tối đa");
    m.teams[0].stock={0,0,0,0};assert(u::research(m,0,Research::Power).result==Result::NoFunds);
}
static void construction(){
    Match m;auto crew=m.units[0].id,enemy=m.units[3].id;
    auto before=m.teams[0].stock;
    assert(u::construction(m,0,{},BuildingKind::Habitat).result==Result::NoSelection);
    assert(u::construction(m,0,{enemy},BuildingKind::Habitat).result==Result::NoSelection);
    assert(u::construction(m,0,{crew},BuildingKind::Habitat).result==Result::Ok);
    assert(u::construction(m,0,{crew},BuildingKind::Tower).detail=="Cần cấp 2");
    assert(m.teams[0].stock==before&&m.unit(crew)->order==Order::Idle);
    assert(m.construct(crew,BuildingKind::Habitat,{5,6})==Result::Ok);
    m.teams[0].stock={0,0,0,0};
    assert(u::construction(m,0,{crew},BuildingKind::Habitat).result==Result::NoFunds);
}
int main(){
    training();research();construction();
    std::cout<<"Command UI: exact engine offer parity, auto producer selection, queue slots, refunds, research and construction restrictions passed\n";
}
