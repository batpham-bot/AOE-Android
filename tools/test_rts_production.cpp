#include "rts_command_ui.h"
#include "rts_save.h"
#include <cassert>
#include <iostream>
using namespace aoe;
using namespace aoe::rts;
namespace ui=command_ui;

Match field(){
    Match m;m.autoOpponent=false;m.units.clear();m.nodes.clear();
    m.teams[0].stock={500,500,500,500};
    m.addBuilding(0,BuildingKind::Habitat,{3,9},true);
    return m;
}
void tick(Match& m,int n){for(int i=0;i<n;++i)m.tick();}
void queueEdits(){
    auto m=field();
    const auto yard=m.addBuilding(0,BuildingKind::Yard,{8,5},true);
    const auto start=m.teams[0].stock;
    assert(m.queueUnit(0,UnitKind::Guard,yard)==Result::Ok);
    assert(m.queueUnit(0,UnitKind::Ranger,yard)==Result::Ok);
    assert(m.queueUnit(0,UnitKind::Guard,yard)==Result::Ok);
    tick(m,30);auto* b=m.building(yard);
    const auto paid=m.teams[0].stock;const int progress=b->trainRemaining;
    assert(progress==spec(UnitKind::Guard).train-30&&m.queued(0)==3);
    assert(ui::jobStatus(m,*b,0)=="Còn 5 giây"&&ui::jobStatus(m,*b,1)=="Chờ khoảng 5 giây");
    assert(m.prioritizeJob(1,yard,2)==Result::Invalid);
    assert(m.prioritizeJob(0,yard,0)==Result::Invalid&&m.prioritizeJob(0,yard,1)==Result::Invalid);
    assert(m.cancelJob(0,yard,99)==Result::Invalid&&m.cancelJob(1,yard,1)==Result::Invalid);
    assert(m.teams[0].stock==paid&&b->trainRemaining==progress&&b->queue[1]==UnitKind::Ranger);
    assert(m.prioritizeJob(0,yard,2)==Result::Ok);
    assert(b->queue[0]==UnitKind::Guard&&b->queue[1]==UnitKind::Guard&&b->queue[2]==UnitKind::Ranger);
    assert(b->trainRemaining==progress&&m.teams[0].stock==paid&&m.queued(0)==3);
    assert(m.cancelJob(0,yard,1)==Result::Ok&&b->queue.size()==2&&b->queue[1]==UnitKind::Ranger);
    for(unsigned i=0;i<4;++i)assert(m.teams[0].stock[i]==paid[i]+spec(UnitKind::Guard).cost[i]);
    assert(b->trainRemaining==progress&&m.queued(0)==2);
    assert(m.cancelJob(0,yard,0)==Result::Ok&&b->queue.front()==UnitKind::Ranger);
    assert(b->trainRemaining==spec(UnitKind::Ranger).train&&m.queued(0)==1);
    for(unsigned i=0;i<4;++i)assert(m.teams[0].stock[i]==start[i]-spec(UnitKind::Ranger).cost[i]);

    save::Snapshot a,c;a.match=m;
    assert(save::decode(save::encode(a),c));
    for(int i=0;i<160;++i){a.match.tick();c.match.tick();assert(save::encode(a)==save::encode(c));}
    assert(a.match.population(0)==1&&a.match.units.front().kind==UnitKind::Ranger&&a.match.queued(0)==0);
    assert(m.cancelLast(0,yard)==Result::Ok&&b->queue.empty()&&b->trainRemaining==0&&m.teams[0].stock==start);
    assert(m.cancelLast(0,yard)==Result::Invalid);
}
void scheduling(){
    auto m=field();
    auto a=m.addBuilding(0,BuildingKind::Yard,{8,5},true);
    auto b=m.addBuilding(0,BuildingKind::Yard,{10,7},true);
    assert(m.trainingOffer(0,UnitKind::Guard).producer==a); // stable tie
    assert(m.queueUnit(0,UnitKind::Ranger,a)==Result::Ok);
    tick(m,40);
    assert(m.queueUnit(0,UnitKind::Guard,b)==Result::Ok);
    assert(m.trainingOffer(0,UnitKind::Guard).producer==a); // 110 vs 130 ticks
    assert(m.queueUnit(0,UnitKind::Guard,a)==Result::Ok);
    assert(m.trainingOffer(0,UnitKind::Guard).producer==b); // 240 vs 130 ticks
    assert(m.trainingOffer(0,UnitKind::Guard,a).producer==a); // explicit choice still honored
}
void waitStates(){
    auto m=field();
    const auto yard=m.addBuilding(0,BuildingKind::Yard,{8,5},true);
    auto* b=m.building(yard);
    assert(m.productionState(*b)==ProductionState::Empty);
    assert(m.queueUnit(0,UnitKind::Guard,yard)==Result::Ok);
    assert(m.productionState(*b)==ProductionState::Training);
    // Reserve all four spawn positions.
    Id gate=0;
    for(auto p:Match::neighbors(m.building(yard)->cell)){
        const auto barrier=m.addBuilding(0,BuildingKind::Barrier,p,true);
        if(same(p,{8,4}))gate=barrier;
    }
    tick(m,spec(UnitKind::Guard).train+10);
    assert(m.productionState(*m.building(yard))==ProductionState::ExitBlocked);
    assert(ui::jobStatus(m,*m.building(yard),0)=="Tắc lối ra"&&m.population(0)==0);
    const auto alternate=m.addBuilding(0,BuildingKind::Yard,{10,8},true);
    assert(m.queueUnit(0,UnitKind::Ranger,alternate)==Result::Ok);
    assert(m.trainingOffer(0,UnitKind::Guard).producer==alternate);
    auto before=m.teams[0].stock;
    assert(m.cancelJob(0,yard,0)==Result::Ok&&m.queued(0)==1);
    for(unsigned i=0;i<4;++i)assert(m.teams[0].stock[i]==before[i]+spec(UnitKind::Guard).cost[i]);
    assert(m.trainingOffer(0,UnitKind::Guard).producer==alternate); // even when stalled yard is empty
    assert(m.queueUnit(0,UnitKind::Guard,yard)==Result::Ok);
    tick(m,spec(UnitKind::Guard).train+2);
    assert(m.productionState(*m.building(yard))==ProductionState::ExitBlocked);
    m.hit(gate,1000);m.tick();
    assert(m.population(0)==1&&m.building(yard)->queue.empty());
    // Losing a population building during training delays spawning, but
    // does not spend resources or discard a completed paid job.
    m=field();const auto producer=m.addBuilding(0,BuildingKind::Yard,{8,5},true);
    for(int i=0;i<5;++i)m.addUnit(0,UnitKind::Crew,{2+i,2});
    assert(m.queueUnit(0,UnitKind::Guard,producer)==Result::Ok);
    for(const auto& house:m.buildings)if(house.kind==BuildingKind::Habitat&&house.owner==0){m.hit(house.id,1000);break;}
    tick(m,spec(UnitKind::Guard).train+5);
    assert(m.productionState(*m.building(producer))==ProductionState::NoCapacity);
    assert(ui::jobStatus(m,*m.building(producer),0)=="Hết chỗ dân");
    const auto stock=m.teams[0].stock;const auto unit=m.units.front().id;
    m.hit(unit,1000);m.tick();
    assert(m.building(producer)->queue.empty()&&m.teams[0].stock==stock&&m.population(0)==5);
}
int main(){
    queueEdits();scheduling();waitStates();
    std::cout<<"Production: per-job refunds, priority, active progress, deterministic scheduling, blocked exit, capacity and save continuation passed\n";
}
