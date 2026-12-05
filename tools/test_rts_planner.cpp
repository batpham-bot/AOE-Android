#include "rts_planner_ui.h"
#include "rts_save_test_utils.h"
#include "field_interaction.h"
#include "vietnamese_text.h"
#include <cassert>
#include <iostream>
using namespace aoe;
using namespace aoe::rts;
namespace p=aoe::rts::planner_ui;
static Stock add(Stock a,const Stock& b){for(unsigned i=0;i<4;++i)a[i]+=b[i];return a;}
static Stock subtract(Stock a,const Stock& b){for(unsigned i=0;i<4;++i)a[i]-=b[i];return a;}
static void advance(Match& m,unsigned ticks){for(unsigned i=0;i<ticks;++i)m.tick();}
static void queue(){
    Match m;m.autoOpponent=false;auto& t=m.teams[0];t.stock={500,500,500,500};const auto start=t.stock;
    const std::array<Research,4> jobs{Research::Tier,Research::Power,Research::Tier,Research::Power};
    const std::array<Stock,4> prices{{{30,15,10,45},{10,12,0,16},{60,30,10,90},{15,17,0,24}}};
    Stock paid{};int wait=0;
    for(unsigned i=0;i<jobs.size();++i){
        auto offer=m.researchOffer(0,jobs[i]);assert(offer.result==Result::Ok&&offer.cost==prices[i]&&offer.waitTicks==wait);
        assert(p::researchButton(m,0,jobs[i]).result==Result::Ok&&t.stock==subtract(start,paid));
        assert(m.queueResearch(0,jobs[i])==Result::Ok);
        paid=add(paid,prices[i]);wait+=Match::researchDuration(jobs[i]);
        assert(t.stock==subtract(start,paid)&&Match::researchReserved(t)==paid&&Match::researchJobs(t)==i+1);
    }
    assert(t.tier==1&&t.power==0&&t.research==Research::Tier&&t.researchQueue.size()==3);
    assert(Match::projectedLevels(t).tier==3&&Match::projectedLevels(t).power==2);
    assert(m.researchOffer(0,Research::Armor).result==Result::QueueFull);
    assert(m.queueResearch(0,Research::Tier)==Result::Invalid&&t.stock==subtract(start,paid));
    assert(m.startResearch(0,Research::Armor)==Result::Invalid);
    advance(m,30);
    const auto refund=add(prices[2],prices[3]);const int remaining=t.researchRemaining;
    assert(Match::researchReserved(t,2)==refund);
    assert(m.cancelResearch(0,2)==Result::Ok&&t.researchRemaining==remaining&&t.researchQueue.size()==1);
    assert(t.stock==add(subtract(start,paid),refund));
    assert(m.cancelResearch(0,2)==Result::Invalid&&Match::researchReserved(t)==add(prices[0],prices[1]));
    assert(m.queueResearch(0,Research::Logistics)==Result::Ok);
    const auto before=t.stock;advance(m,unsigned(remaining));
    assert(t.stock==before&&t.tier==2&&t.research==Research::Power&&t.researchRemaining==180);
    assert(Match::researchReserved(t)==add(prices[1],Stock{10,12,0,16}));
    advance(m,100);const auto back=Match::researchReserved(t);
    assert(m.cancelResearch(0,0)==Result::Ok&&t.stock==add(before,back));
    assert(t.tier==2&&t.power==0&&t.research==Research::None&&t.researchQueue.empty()&&t.researchRemaining==0);
    assert(t.stock==subtract(start,prices[0])&&Match::validResearchQueue(t));
    assert(m.queueResearch(-1,Research::Power)==Result::Invalid&&m.cancelResearch(2,0)==Result::Invalid);
    assert(m.queueResearch(0,Research::None)==Result::Invalid);
    t.stock={0,0,0,0};assert(m.queueResearch(0,Research::Power)==Result::NoFunds);
    t.stock=start;t.power=2;assert(m.researchOffer(0,Research::Power).result==Result::NeedsTier);
    assert(m.queueResearch(0,Research::Tier)==Result::Ok&&m.queueResearch(0,Research::Power)==Result::Ok);
    advance(m,420);assert(t.tier==3&&t.power==3&&Match::researchJobs(t)==0);
}
static void training(){
    Match m;m.autoOpponent=false;auto& t=m.teams[0];
    const auto before=t.stock;
    auto offer=m.trainingBatchOffer(0,UnitKind::Crew,3);assert(offer.accepted==1&&offer.limit==Result::NoCapacity&&t.stock==before);
    auto actual=m.queueTrainingBatch(0,UnitKind::Crew,3);assert(actual.accepted==offer.accepted&&actual.cost==offer.cost&&actual.limit==offer.limit);
    assert(t.stock==subtract(before,actual.cost)&&m.queued(0)==1);
    assert(m.trainingBatchOffer(0,UnitKind::Crew,0).limit==Result::Invalid);
    assert(m.trainingBatchOffer(0,UnitKind::Crew,4).limit==Result::Invalid);
    assert(m.trainingBatchOffer(2,UnitKind::Crew,1).limit==Result::Invalid);
    m.addBuilding(0,BuildingKind::Habitat,{3,9},true);
    m.addBuilding(0,BuildingKind::Habitat,{2,8},true);
    const auto a=m.addBuilding(0,BuildingKind::Yard,{6,6},true),b=m.addBuilding(0,BuildingKind::Yard,{7,6},true);
    assert(m.trainingBatchOffer(0,UnitKind::Rover,3).limit==Result::NeedsTier);
    assert(m.trainingBatchOffer(0,UnitKind::Guard,3,m.core(0)).limit==Result::NoProducer);
    t.stock={100,8,100,200};
    offer=m.trainingBatchOffer(0,UnitKind::Guard,3);assert(offer.accepted==1&&offer.limit==Result::NoFunds);
    actual=m.queueTrainingBatch(0,UnitKind::Guard,3);
    assert(actual.accepted==1&&actual.cost==spec(UnitKind::Guard).cost&&m.building(a)->queue.size()==1);
    t.stock={500,500,500,500};const auto stock=t.stock;
    offer=m.trainingBatchOffer(0,UnitKind::Guard,3);
    assert(offer.accepted==3&&offer.limit==Result::Ok&&m.building(a)->queue.size()==1&&m.building(b)->queue.empty());
    actual=m.queueTrainingBatch(0,UnitKind::Guard,3);
    assert(actual.accepted==3&&actual.cost==offer.cost&&t.stock==subtract(stock,actual.cost));
    assert(m.building(a)->queue.size()==2&&m.building(b)->queue.size()==2);
    offer=m.trainingBatchOffer(0,UnitKind::Guard,3,a);assert(offer.accepted==1&&offer.limit==Result::QueueFull);
    assert(m.queueTrainingBatch(0,UnitKind::Guard,3,a).accepted==1&&m.building(a)->queue.size()==3);
    assert(m.queueResearch(0,Research::Armor)==Result::Ok);
    const auto budget=p::budget(m,0);assert(budget.available==t.stock);
    assert(budget.training==Stock({0,40,0,114})&&budget.research==Stock({10,12,0,16}));
    assert(budget.paid==add(budget.training,budget.research));
    advance(m,180);assert(p::budget(m,0).research==Stock({})&&m.teams[0].armor==1);
}
// Compare batch planning against the original sequential engine on many
// stock/capacity/producer combinations; no random terrain or assets.
static void batchParity(){
    for(int variant=0;variant<64;++variant){
        Match m;m.autoOpponent=false;auto& t=m.teams[0];
        t.tier=1+variant%3;t.stock={variant*3,variant%24,20,variant*2};
        if(variant%2)m.addBuilding(0,BuildingKind::Habitat,{3,9},true);
        auto a=m.addBuilding(0,BuildingKind::Yard,{6,6},variant%5!=0);
        m.addBuilding(0,BuildingKind::Yard,{7,6},true);
        m.addBuilding(0,BuildingKind::MachineShop,{10,6},variant%7!=0);
        if(variant%3==0)m.queueUnit(0,UnitKind::Guard,a);
        for(unsigned k=0;k<unitSpecs.size();++k)for(unsigned n:{1u,3u})for(Id selected:{Id(0),a,m.core(1)}){
            Match model=m,batched=m;
            const auto kind=static_cast<UnitKind>(k);unsigned expected=0;Result stop=Result::Ok;
            for(;expected<n;++expected){stop=model.queueUnit(0,kind,selected);if(stop!=Result::Ok)break;}
            const auto preview=m.trainingBatchOffer(0,kind,n,selected);
            assert(preview.accepted==expected&&preview.limit==stop);
            const auto actual=batched.queueTrainingBatch(0,kind,n,selected);
            assert(actual.accepted==preview.accepted&&actual.cost==preview.cost&&actual.limit==preview.limit);
            assert(batched.teams[0].stock==model.teams[0].stock&&batched.buildings.size()==model.buildings.size());
            for(std::size_t i=0;i<model.buildings.size();++i)
                assert(batched.buildings[i].queue==model.buildings[i].queue&&batched.buildings[i].trainRemaining==model.buildings[i].trainRemaining);
        }
    }
}
static void saved(){
    save::Snapshot s,restored;auto& m=s.match;m.autoOpponent=false;
    m.teams[0].stock=m.teams[1].stock={500,500,500,500};
    for(auto kind:{Research::Tier,Research::Power,Research::Armor,Research::Tier})assert(m.queueResearch(0,kind)==Result::Ok);
    for(auto kind:{Research::Logistics,Research::Tier})assert(m.queueResearch(1,kind)==Result::Ok);
    advance(m,91);
    auto bytes=save::encode(s);
    assert(save::decode(bytes,restored)&&save::encode(restored)==bytes);
    auto put=[](save::Bytes& v,std::size_t offset,unsigned word){for(unsigned i=0;i<4;++i)v[offset+i]=std::uint8_t(word>>(i*8));};
    const auto pos=bytes.size()-4-s.explored.size()-save::test::waypointTailBytes(s)-save::statsTailBytes-save::researchTailBytes;
    auto reject=[&](std::size_t offset,unsigned value){
        auto bad=bytes;put(bad,offset,value);save::test::repairChecksum(bad);
        assert(!save::decode(bad,restored)&&save::encode(restored)==bytes);
    };
    reject(pos,0);reject(pos,5);reject(pos+4,1); // hole, enum, tier sequence would exceed max
    reject(pos+4*(researchJobLimit-1)+8,1); // opponent has an empty second slot
    for(int i=0;i<900;++i){m.tick();restored.match.tick();assert(save::encode(s)==save::encode(restored));}
    assert(m.teams[0].tier==3&&m.teams[0].power==1&&m.teams[0].armor==1&&m.teams[1].tier==2);
    assert(m.queueResearch(0,Research::Logistics)==Result::Ok);
    auto old=save::test::v6Fixture(s);assert(save::decode(old,restored));
    assert(restored.match.teams[0].research==Research::Logistics&&restored.match.teams[0].researchQueue.empty());
    assert(save::encode(save::test::migrated(s))==save::encode(restored));
    // An old idle team cannot accept pending records with a valid checksum.
    auto bad=save::encode(s);put(bad,bad.size()-4-s.explored.size()-save::test::waypointTailBytes(s)-save::statsTailBytes-save::researchTailBytes+12,1);
    save::test::repairChecksum(bad);assert(!save::decode(bad,restored));
}
static void layout(){
    using prototype_ui::Rect;
    auto contains=[](Rect a,Rect b){return a.contains(b.x,b.y)&&a.contains(b.x+b.w-1,b.y+b.h-1);};
    auto overlaps=[](Rect a,Rect b){return a.x<b.x+b.w&&b.x<a.x+a.w&&a.y<b.y+b.h&&b.y<a.y+a.h;};
    for(unsigned i=0;i<p::tabNames.size();++i){
        assert(contains(p::panel,p::tab(i))&&!overlaps(p::tab(i),p::trainScope));
        assert(vi::width(p::tabNames[i],2)<p::tab(i).w-8);
    }
    for(unsigned i=0;i<4;++i){
        assert(contains(p::panel,p::jobRow(i))&&contains(p::researchRow(i),p::enqueue(i)));
        assert(!overlaps(p::jobRow(i),p::researchRow(i))&&!overlaps(p::jobRow(i),p::cancel));
        assert(aoe::field_ui::sameTarget(p::enqueue(i),p::enqueue(i).x,p::enqueue(i).y,p::enqueue(i).x+5,p::enqueue(i).y+5));
    }
    for(unsigned i=0;i<5;++i){
        assert(!overlaps(p::trainRow(i),p::trainScope)&&contains(p::trainRow(i),p::trainButton(i,1))&&contains(p::trainRow(i),p::trainButton(i,3)));
        assert(!overlaps(p::trainButton(i,1),p::trainButton(i,3)));
    }
    p::View view;Match m;m.autoOpponent=false;
    assert(!view.cancellable(m.teams[0]));m.teams[0].stock={500,500,500,500};
    assert(m.queueResearch(0,Research::Tier)==Result::Ok);view.select(m.teams[0],0);assert(view.cancellable(m.teams[0]));
    view.change(p::Tab::Training);assert(!view.cancellable(m.teams[0]));
}
int main(){queue();training();batchParity();saved();layout();std::cout<<"Planner: priced research chains, suffix refunds, batch limits, budget, v7 save validation, v6 migration and touch layout passed\n";}
