#pragma once
#include "rts_match.h"
namespace aoe::rts {
// Isolated deterministic engine diagnostic; never touches the active match or saves.
inline bool deviceTest(void (*report)(const char*, bool)) {
    bool all=true;
    auto check=[&](const char* name,bool ok){report(name,ok);all=all&&ok;};
    auto ticks=[](Match& m,int n){for(int i=0;i<n;++i)m.tick();};
    auto first=[](const Match& m,UnitKind k){for(const auto& u:m.units)if(u.owner==0&&u.kind==k)return u.id;return Id(0);};
    Match m;m.autoOpponent=false;
    auto crew=first(m,UnitKind::Crew),guard=first(m,UnitKind::Guard);
    bool moved=m.moveGroup({crew,guard},{10,8})==Result::Ok;
    ticks(m,120);check("movement",moved&&m.unit(crew)&&m.unit(guard)&&!same(m.cell(*m.unit(crew)),m.cell(*m.unit(guard))));
    Match economy;economy.autoOpponent=false;crew=first(economy,UnitKind::Crew);
    auto before=economy.teams[0].stock[0];auto remaining=economy.nodes[0].remaining;
    bool gather=economy.gather(crew,0)==Result::Ok;ticks(economy,400);
    check("gather",gather&&economy.teams[0].stock[0]>before&&economy.nodes[0].remaining<remaining);
    Match build;build.autoOpponent=false;crew=first(build,UnitKind::Crew);
    bool placed=build.construct(crew,BuildingKind::Habitat,{6,6})==Result::Ok;ticks(build,200);
    auto* habitat=build.buildingAt({6,6});check("construction",placed&&habitat&&habitat->complete()&&build.capacity(0)==9);
    Match train;train.autoOpponent=false;bool queued=train.queueUnit(0,UnitKind::Crew)==Result::Ok;ticks(train,199);
    check("training",queued&&train.population(0)==5&&train.queued(0)==0);
    Match tech;tech.autoOpponent=false;bool research=tech.startResearch(0,Research::Tier)==Result::Ok;ticks(tech,240);
    check("research",research&&tech.teams[0].tier==2);
    Match combat;combat.autoOpponent=false;auto enemy=combat.core(1);combat.hit(enemy,spec(BuildingKind::Core).hp-25);
    auto ram=combat.addUnit(0,UnitKind::Ram,{24,8});bool attack=combat.attack(ram,enemy)==Result::Ok;ticks(combat,160);
    check("combat",attack&&combat.result==1);
    return all;
}
}
