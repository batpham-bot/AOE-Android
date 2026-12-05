#include "rts_report_ui.h"
#include "rts_save_test_utils.h"
#include "rts_session_clock.h"
#include "vietnamese_text.h"
#include <cassert>
#include <iostream>
using namespace aoe;
using namespace aoe::rts;
namespace report=aoe::rts::report_ui;

void runTicks(Match& m,int n){while(n--&&!m.result)m.tick();}
void setWord(save::Bytes& bytes,std::size_t pos,std::uint32_t value){
    for(unsigned i=0;i<4;++i)bytes.at(pos+i)=std::uint8_t(value>>(i*8));
}
void economyAndCombat(){
    save::Snapshot snapshot;auto& m=snapshot.match;m.autoOpponent=false;
    auto& t=m.teams[0];auto& stats=t.stats;
    for(auto v:stats.values)assert(!v);
    t.stock={500,500,500,500}; // test fixture, not counted as delivery
    const auto worker=m.units.front().id;
    assert(m.gather(worker,0)==Result::Ok);
    for(int i=0;i<1000&&!stats.get(Stat::Delivered,0);++i)m.tick();
    assert(stats.get(Stat::Delivered,0)>0&&t.stock[0]==500+int(stats.get(Stat::Delivered,0)));
    m.idle(*m.unit(worker));
    const auto core=m.core(0);
    const auto cost=spec(UnitKind::Crew).cost;
    assert(m.queueUnit(0,UnitKind::Crew)==Result::Ok&&m.cancelLast(0,core)==Result::Ok);
    for(unsigned i=0;i<4;++i){
        assert(stats.get(Stat::Paid,i)==unsigned(cost[i]));
        assert(stats.get(Stat::Refunded,i)==unsigned(cost[i]));
    }
    assert(stats.get(Stat::Trained)==0);
    assert(m.queueUnit(0,UnitKind::Crew)==Result::Ok);
    for(int i=0;i<400&&!stats.get(Stat::Trained);++i)m.tick();
    assert(stats.get(Stat::Trained)==1);
    assert(m.construct(worker,BuildingKind::Habitat,{5,5})==Result::Ok);
    const auto site=m.unit(worker)->target;
    for(int i=0;i<300&&!stats.get(Stat::Built);++i)m.tick();
    assert(m.building(site)&&m.building(site)->complete()&&stats.get(Stat::Built)==1);
    assert(m.construct(worker,BuildingKind::Depot,{6,5})==Result::Ok);
    auto unfinished=m.unit(worker)->target;
    const auto refund=m.constructionRefund(0,unfinished);
    auto prior=stats.get(Stat::Refunded,0);
    assert(m.cancelConstruction(0,unfinished)==Result::Ok);
    assert(stats.get(Stat::Refunded,0)==prior+unsigned(refund[0])&&stats.get(Stat::StructuresLost)==0);
    // Repair and clinic spending are included, but not counted as construction.
    m.hit(site,20);assert(m.workAt(worker,site)==Result::Ok);
    prior=stats.get(Stat::Paid,0);
    for(int i=0;i<300&&m.building(site)->hp<spec(BuildingKind::Habitat).hp;++i)m.tick();
    assert(stats.get(Stat::Paid,0)==prior+3&&stats.get(Stat::Built)==1);
    t.tier=2;
    m.addBuilding(0,BuildingKind::Exchange,{3,5},true);
    const auto timber=stats.get(Stat::Paid,0),metal=stats.get(Stat::Delivered,1);
    assert(m.trade(0,0,1,10)==Result::Ok);
    assert(stats.get(Stat::Paid,0)==timber+10&&stats.get(Stat::TradeIn,1)==6&&stats.get(Stat::Delivered,1)==metal);
    const auto clinic=m.addBuilding(0,BuildingKind::Clinic,{3,8},true);
    const auto patient=m.addUnit(0,UnitKind::Guard,{3,10});
    m.hit(patient,20);auto provisions=stats.get(Stat::Paid,3);
    m.healAt(*m.building(clinic));
    assert(stats.get(Stat::Paid,3)==provisions+1);
    assert(m.queueResearch(0,Research::Power)==Result::Ok);
    runTicks(m,Match::researchDuration(Research::Power));
    assert(stats.get(Stat::ResearchDone)==1);
    // Armor and overkill: only actual removed HP, once per casualty.
    const auto enemy=m.addUnit(1,UnitKind::Guard,{13,7});
    m.teams[1].tier=2;m.teams[1].armor=2;
    const auto hp=m.unit(enemy)->hp;
    assert(m.strike(patient,0,StrikeKind::Melee,3,10,enemy,8));
    assert(stats.get(Stat::Damage)==6&&stats.get(Stat::Defeated)==0);
    assert(m.strike(patient,0,StrikeKind::Melee,3,10,enemy,10000));
    assert(!m.strike(patient,0,StrikeKind::Melee,3,10,enemy,10000));
    assert(stats.get(Stat::Damage)==unsigned(hp)&&stats.get(Stat::Defeated)==1&&m.teams[1].stats.get(Stat::Lost)==1);
    assert(!report::value(m,report::Tab::Military,1,1));
    const auto enemyCore=m.core(1);
    const auto coreHP=m.building(enemyCore)->hp;
    assert(m.strike(patient,0,StrikeKind::Melee,3,10,enemyCore,10000));
    m.tick();
    assert(m.result==1&&stats.get(Stat::Damage)==unsigned(hp+coreHP)&&stats.get(Stat::StructuresDestroyed)==1);
    assert(m.teams[1].stats.get(Stat::StructuresLost)==1&&report::value(m,report::Tab::Military,1,1)==1);
    assert(report::value(m,report::Tab::Income,5,0)==6&&report::value(m,report::Tab::Military,6,0)==unsigned(hp+coreHP));
    // Exact saved values including the speed; no counters added by loading.
    snapshot.speed=Speed::Double;save::Snapshot loaded;
    const auto bytes=save::encode(snapshot);
    assert(save::decode(bytes,loaded)&&save::encode(loaded)==bytes);
    const auto offset=bytes.size()-4-snapshot.explored.size()-save::test::waypointTailBytes(snapshot)-save::statsTailBytes;
    auto bad=bytes;setWord(bad,offset,99);save::test::repairChecksum(bad);
    assert(!save::decode(bad,loaded)&&save::encode(loaded)==bytes);
    bad=bytes;setWord(bad,offset+4,0xffffffffu);save::test::repairChecksum(bad);
    assert(!save::decode(bad,loaded));
    bad=bytes;setWord(bad,offset+16,0xffffffffu);save::test::repairChecksum(bad);
    assert(!save::decode(bad,loaded));
    assert(save::decode(save::test::v10Fixture(snapshot),loaded));
    assert(save::encode(loaded)==save::encode(save::test::migrated(snapshot)));
    assert(loaded.match.statsSince==m.elapsed+1&&report::coverage(loaded.match)!="Tính từ đầu trận");
    m.reset();for(const auto& team:m.teams)for(auto v:team.stats.values)assert(!v);
    assert(!m.statsSince);
}
void clocks(){
    save::Snapshot a,b,c;
    auto play=[](save::Snapshot& s,Speed speed,unsigned ms){
        SessionClock clock(0);
        for(unsigned time=50;time<=ms;time+=50){
            clock.frame(time,false,speed);
            while(clock.consume(step))s.match.tick();
        }
    };
    play(a,Speed::Half,10000);play(b,Speed::Normal,5000);play(c,Speed::Double,2500);
    assert(a.match.elapsed==100&&save::encode(a)==save::encode(b)&&save::encode(a)==save::encode(c));
    SessionClock clock(0);
    clock.frame(50000,false,Speed::Double);
    int count=0;while(clock.consume(step))++count;assert(count==10);
    clock.lifecycle(SessionEvent::Background,50010);
    clock.frame(60000,false,Speed::Double);assert(!clock.consume(step));
    clock.lifecycle(SessionEvent::Foreground,70000);
    clock.frame(70025,false,Speed::Double);assert(clock.consume(step)&&!clock.consume(step));
    clock.frame(80000,true,Speed::Double);assert(!clock.consume(step));
    clock.frame(80050,false,Speed::Half);assert(!clock.consume(step));
    clock.frame(80100,false,Speed::Half);assert(clock.consume(step)&&!clock.consume(step));
    assert(nextSpeed(nextSpeed(nextSpeed(Speed::Normal)))==Speed::Normal);
    // Even a v10 save at tick zero must be identified as partial history.
    save::Snapshot initial,loaded;
    assert(save::decode(save::test::v10Fixture(initial),loaded)&&loaded.match.statsSince==1);
    assert(report::coverage(loaded.match)!="Tính từ đầu trận");
    // A real mid-production v10 save already paid for the job. New records
    // count the subsequent completed unit without inventing its prior cost.
    initial.match.autoOpponent=false;
    initial.match.teams[0].stock={500,500,500,500};
    assert(initial.match.queueUnit(0,UnitKind::Crew)==Result::Ok);
    runTicks(initial.match,11);
    assert(save::decode(save::test::v10Fixture(initial),loaded));
    assert(loaded.match.statsSince==12&&loaded.match.teams[0].stats.get(Stat::Paid,3)==0);
    runTicks(loaded.match,200);
    assert(loaded.match.teams[0].stats.get(Stat::Trained)==1&&loaded.match.teams[0].stats.get(Stat::Paid,3)==0);
    const auto resumed=save::encode(loaded);
    save::Snapshot again;assert(save::decode(resumed,again)&&save::encode(again)==resumed&&again.match.statsSince==12);
}
void layout(){
    auto fits=[](const char* s,int width){return vi::width(s,2)<=width;};
    for(unsigned j=0;j<report::tabs.size();++j){
        assert(report::panel.contains(report::tab(j).x,report::tab(j).y));
        assert(fits(report::tabs[j],report::tab(j).w-10));
        for(unsigned i=0;i<report::rowCount;++i){
            const auto r=report::row(i);
            assert(report::panel.contains(r.x+r.w-1,r.y+r.h-1)&&r.y+r.h<=report::close.y);
            assert(vi::width(report::label(static_cast<report::Tab>(j),i),2)<=360);
        }
    }
    assert(report::review.y>=prototype_ui::nextMission.y+prototype_ui::nextMission.h);
}
int main(){economyAndCombat();clocks();layout();std::cout<<"Measured economy, casualties, damage, speed, v11/legacy saves, private statistics and report layout passed\n";}
