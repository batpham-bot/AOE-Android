#include "rts_campaign.h"
#include "rts_save_test_utils.h"
#include "prototype_ui.h"
#include "vietnamese_text.h"
#include <cassert>
#include <iostream>
using namespace aoe;
using namespace aoe::rts;

void word(save::Bytes& bytes,std::size_t at,unsigned value){
    for(unsigned i=0;i<4;++i)bytes.at(at+i)=std::uint8_t(value>>(8*i));
}
void checksum(save::Bytes& bytes){word(bytes,bytes.size()-4,save::checksum(bytes,bytes.size()-4));}
std::vector<Id> guards(const Match& m,int owner){
    std::vector<Id> ids;for(auto& u:m.units)if(u.owner==owner&&u.kind!=UnitKind::Crew)ids.push_back(u.id);return ids;
}
save::Snapshot signalMatch(){
    save::Snapshot s;s.match.reset(Mission::SignalNetwork);s.match.autoOpponent=false;
    s.explored.assign(s.match.board().cells(),0);return s;
}
int main(int argc,char** argv){
    assert(argc==2);
    auto s=signalMatch();auto& m=s.match;
    assert(m.board().columns==42&&m.board().rows==28&&m.controlledSignals()==0);
    for(auto c:signalCells){
        assert(!m.blocked(c)&&m.signalSite(c));
        assert(m.constructionCheck(m.units.front().id,BuildingKind::Habitat,c)==Result::Blocked);
        assert(!m.path(m.units.front(),c).empty());
    }
    const auto ids=guards(m,0);assert(ids.size()==2);
    // Workers and towers do not claim objectives. Use real commands and
    // movement to reach both positions, not injected occupation state.
    auto worker=m.units.front().id;
    assert(m.move(worker,signalCells[2])==Result::Ok);
    assert(m.move(ids[0],signalCells[0])==Result::Ok);
    assert(m.move(ids[1],signalCells[1])==Result::Ok);
    for(int i=0;i<1200&&(!m.signalTicks||m.unit(worker)->order!=Order::Idle);++i)m.tick();
    assert(m.signalState(2)==SignalState::Neutral&&m.controlledSignals()==2&&m.signalTicks>0&&m.signalTicks<signalHoldTicks);
    auto mid=save::encode(s);save::Snapshot restored;
    assert(save::decode(mid,restored)&&restored.match.signalTicks==m.signalTicks);
    assert(save::encode(restored)==mid);
    auto bad=save::test::v10Fixture(s);word(bad,4,9);checksum(bad);assert(!save::decode(bad,restored));
    for(unsigned i=0;i<campaignMissionCount-1;++i){
        save::Snapshot old,decoded;old.match.reset(static_cast<Mission>(i));old.explored.assign(old.match.board().cells(),0);
        old.match.tick();const auto current=save::encode(save::test::migrated(old));
        auto v9=save::test::v10Fixture(old);word(v9,4,9);checksum(v9);
        assert(save::decode(v9,decoded)&&save::encode(decoded)==current);
    }
    bad=mid;word(bad,bad.size()-4-s.explored.size()-save::test::waypointTailBytes(s)-save::statsTailBytes-4,signalHoldTicks+1);checksum(bad);
    assert(!save::decode(bad,restored)&&save::encode(restored)==mid);
    // Holding is uninterrupted: a live hostile unit inside one zone resets
    // all accumulated time, even if neither side attacks.
    const auto enemy=m.addUnit(1,UnitKind::Guard,{21,5});
    m.unit(enemy)->stance=Stance::Passive;
    for(auto id:ids)m.unit(id)->stance=Stance::Passive;
    assert(m.signalState(0)==SignalState::Contested);
    assert(m.knownSignalState(0,[](float,float){return false;})==SignalState::Friendly);
    m.tick();assert(m.signalTicks==0&&!m.result);
    assert(m.move(enemy,{25,5})==Result::Ok);
    for(int i=0;i<200&&!m.signalTicks;++i)m.tick();
    assert(m.signalTicks==1&&m.controlledSignals()==2);
    while(m.signalTicks<signalHoldTicks-1){m.tick();assert(!m.result);}
    assert(save::decode(save::encode(s),restored));
    m.tick();restored.match.tick();
    assert(m.result==1&&m.core(1)&&m.signalTicks==signalHoldTicks&&save::encode(s)==save::encode(restored));
    assert(save::decode(save::encode(s),restored)&&restored.match.result==1);
    auto lost=restored.match;lost.result=0;lost.signalTicks=signalHoldTicks-1;
    lost.hit(lost.core(0),10000);lost.tick();assert(lost.result==-1);
    auto alternate=signalMatch();alternate.match.hit(alternate.match.core(1),10000);alternate.match.tick();
    assert(alternate.match.result==1);
    // An AI challenger is sent by the actual strategy when an objective
    // is occupied, while Relaxed leaves the gentle opening intact.
    for(auto difficulty:{Difficulty::Relaxed,Difficulty::Standard,Difficulty::Veteran}){
        Match ai;ai.reset(Mission::SignalNetwork,difficulty);
        ai.addUnit(0,UnitKind::Guard,signalCells[0]);ai.elapsed=15*hz;ai.aiTick();
        const auto count=std::count_if(ai.units.begin(),ai.units.end(),[](const Unit& u){
            return u.owner==1&&u.order==Order::AttackMove&&same(u.goal,signalCells[0]);
        });
        assert(count==(difficulty==Difficulty::Relaxed?0:1));
    }
    // Campaign history is independent of match slots, best times are
    // per mission and difficulty, losses and repeat loads change nothing.
    campaign::Progress history,loaded;
    assert(!history.record(lost)&&!history.record(Match{}));
    assert(history.record(m)&&!history.record(m));
    assert(history.cleared(Difficulty::Standard)==1&&history.cleared(Difficulty::Veteran)==0);
    auto faster=m;faster.elapsed-=20;assert(history.record(faster)&&!history.record(m));
    auto hard=m;hard.difficulty=Difficulty::Veteran;assert(history.record(hard));
    assert(history.record(alternate.match)&&history.best(Mission::SignalNetwork,Difficulty::Standard)==alternate.match.elapsed);
    assert(campaign::timeLabel(0)=="0:00"&&campaign::timeLabel(1201)=="1:01");
    Match other;other.autoOpponent=false;other.hit(other.core(1),10000);other.tick();assert(history.record(other));
    assert(history.cleared(Difficulty::Standard)==2&&history.cleared(Difficulty::Veteran)==1);
    Match skirmish;skirmish.reset(Mission::Skirmish);skirmish.autoOpponent=false;
    skirmish.hit(skirmish.core(1),10000);skirmish.tick();
    assert(skirmish.result==1&&!history.record(skirmish)&&history.best(Mission::Skirmish,Difficulty::Standard)==0);
    auto ledger=campaign::encode(history);
    assert(campaign::decode(ledger,loaded)&&loaded.records==history.records);
    auto previous=ledger;previous.erase(previous.end()-4-4*difficultyCount,previous.end()-4);word(previous,8,campaignMissionCount-1);checksum(previous);
    assert(campaign::decode(previous,loaded)&&loaded.cleared(Difficulty::Standard)==1&&loaded.best(Mission::SignalNetwork,Difficulty::Standard)==0);
    assert(campaign::decode(ledger,loaded));
    auto corrupt=ledger;word(corrupt,16,campaign::maxTicks+1);checksum(corrupt);
    assert(!campaign::decode(corrupt,loaded)&&loaded.records==history.records);
    corrupt=ledger;corrupt.back()^=1;assert(!campaign::decode(corrupt,loaded));
    const auto path=std::filesystem::path(argv[1])/"campaign.dat";
    assert(!campaign::read(path,loaded)&&campaign::write(path,history));
    loaded={};assert(campaign::read(path,loaded)&&loaded.records==history.records);
    const auto slot=std::filesystem::path(argv[1])/"match.sav";
    assert(save::write(slot,s)&&save::read(slot,restored));
    assert(campaign::read(path,loaded)&&loaded.records==history.records);
    // Layout accommodates mission selection and skirmish, status and a separate close action.
    namespace ui=aoe::prototype_ui;
    for(unsigned i=0;i<missionCount;++i){
        const auto row=ui::missionRow(i);
        assert(ui::missionHit(row.x+5,row.y+5)==static_cast<int>(i));
        assert(row.y+row.h<ui::missionCancel.y);
    }
    assert(ui::missionHit(ui::missionCancel.x,ui::missionCancel.y)==-1);
    std::cout<<"Five missions, signal control, AI contest, save migration, independent campaign records passed\n";
}
