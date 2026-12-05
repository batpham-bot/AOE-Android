#include "prototype_ui.h"
#include "vietnamese_text.h"
#include "terrain_tile.h"
#include <cassert>
#include <set>
#include <utility>
#include <iostream>
using namespace aoe;

int main(){
    using namespace prototype_ui;
    std::set<Action> actions;
    for (unsigned i=0;i<pageNames.size();++i){
        const auto tab=tabRect(i);
        assert(tabHit(tab.x+tab.w/2,tab.y+tab.h/2)==int(i));
        assert(commandPanel.contains(tab.x,tab.y));
        assert(tabHit(tab.x+tab.w,tab.y)==-1);
        const auto page=static_cast<Page>(i);
        const auto c=commands(page);
        for(unsigned j=0;j<c.count;++j){
            const auto r=actionRect(j,c.count);
            assert(r.w>=96 && r.h>=40 && commandPanel.contains(r.x,r.y));
            assert(actionHit(page,r.x,r.y)==c.data+j);
            assert(actionHit(page,r.x+r.w-1,r.y+r.h-1)==c.data+j);
            assert(actionHit(page,r.x+r.w,r.y)==nullptr);
            const bool fresh=actions.emplace(c.data[j].action).second;
            assert(fresh||c.data[j].action==Action::Crew);
            assert(!viewport.contains(r.x,r.y));
        }
        assert(actionHit(page,480,250)==nullptr);
    }
    assert(actions.size()==53);
    for(unsigned i=0;i<5;++i){
        auto row=armyRow(i),button=armySelect(i);
        assert(armyPanel.contains(row.x,row.y)&&armyPanel.contains(row.x+row.w-1,row.y+row.h-1));
        assert(row.contains(button.x,button.y)&&row.contains(button.x+button.w-1,button.y+button.h-1));
        assert(armyHit(button.x,button.y)==int(i)&&armyHit(button.x+button.w-1,button.y+button.h-1)==int(i));
        assert(armyHit(row.x,row.y)==-1&&armyHit(button.x+button.w,button.y)==-1);
    }
    for(auto rect:{armyWounded,armyAll,armyRetreat,armyHeal,armyDefensive,armyAssault,armyPassive,armyClose})
        assert(armyPanel.contains(rect.x,rect.y)&&armyPanel.contains(rect.x+rect.w-1,rect.y+rect.h-1)&&armyHit(rect.x,rect.y)==-1);
    for(unsigned i=0;i<4;++i){
        auto row=economyRow(i),button=economyAssign(i);
        assert(economyPanel.contains(row.x,row.y)&&economyPanel.contains(row.x+row.w-1,row.y+row.h-1));
        assert(row.contains(button.x,button.y)&&row.contains(button.x+button.w-1,button.y+button.h-1));
        assert(economyHit(button.x+2,button.y+2)==int(i));
        assert(economyHit(row.x,row.y)==-1);
    }
    for(auto rect:{economyIdle,economySelected,economyAllIdle,economyQuantity,economyClose}){
        assert(economyPanel.contains(rect.x,rect.y)&&economyPanel.contains(rect.x+rect.w-1,rect.y+rect.h-1));
        assert(economyHit(rect.x,rect.y)==-1);
    }
    for(unsigned i=0;i<producersPerPage;++i){
        const auto row=producerRow(i);
        assert(producerPanel.contains(row.x,row.y)&&producerPanel.contains(row.x+row.w-1,row.y+row.h-1));
        assert(producerHit(row.x+5,row.y+5)==int(i)&&producerHit(row.x,row.y+row.h)==-1);
        const auto name=producerName(i);
        assert(row.contains(name.x,name.y)&&row.contains(name.x+name.w-1,name.y+name.h-1));
        assert(producerSlotHit(i,name.x,name.y)==-1);
        for(unsigned j=0;j<3;++j){
            auto q=queueSlot(i,j);
            assert(row.contains(q.x,q.y)&&row.contains(q.x+q.w-1,q.y+q.h-1));
            assert(!name.contains(q.x,q.y)&&producerSlotHit(i,q.x,q.y)==int(j));
            assert(producerSlotHit(i,q.x+q.w-1,q.y+q.h-1)==int(j));
            assert(producerSlotHit(i,q.x+q.w,q.y)==-1);
        }
    }
    for(auto r:{producerPrev,producerNext,producerClose,producerPriority,producerCancelJob,producerPlan})
        assert(producerPanel.contains(r.x,r.y)&&producerHit(r.x,r.y)==-1);
    assert(!viewport.contains(mapButton.x,mapButton.y));
    assert(viewport.contains(minimap.x,minimap.y));
    assert(viewport.contains(minimap.x+minimap.w-1,minimap.y+minimap.h-1));

    for(unsigned i=0;i<3;++i){
        const auto d=difficultyRect(i);
        assert(missionPanel.contains(d.x,d.y)&&missionPanel.contains(d.x+d.w-1,d.y+d.h-1));
        assert(difficultyHit(d.x+d.w/2,d.y+d.h/2)==int(i));
        assert(difficultyHit(d.x+d.w,d.y)==-1 && missionHit(d.x,d.y)==-1);
    }
    for(unsigned i=0;i<rts::missionCount;++i){
        const auto row=missionRow(i);
        assert(missionPanel.contains(row.x,row.y)&&missionHit(row.x+5,row.y+5)==int(i));
        assert(missionHit(row.x,row.y+row.h)==-1);
    }
    assert(missionHit(missionCancel.x,missionCancel.y)==-1);
    for(unsigned i=0;i<3;++i){
        const auto digit=mapCodeDigit(i);
        assert(digit.w>=44&&digit.h>=40);
        assert(missionPanel.contains(digit.x,digit.y)&&missionPanel.contains(digit.x+digit.w-1,digit.y+digit.h-1));
        assert(missionHit(digit.x,digit.y)==-1&&!missionCancel.contains(digit.x,digit.y));
        assert(nextMapCodeDigit(999,i)==999-9*mapCodePlaces[i]);
        assert(nextMapCodeDigit(0,i)==mapCodePlaces[i]);
    }

    for(auto rect:{guidePrev,guideNext,guideClose}){
        assert(guidePanel.contains(rect.x,rect.y)&&guidePanel.contains(rect.x+rect.w-1,rect.y+rect.h-1));
    }
    for(unsigned i=0;i<guidePages.size();++i){
        assert(guideNavigate(i,guidePrev.x,guidePrev.y)==(i?i-1:i));
        assert(guideNavigate(i,guideNext.x,guideNext.y)==std::min<unsigned>(i+1,guidePages.size()-1));
        assert(guideNavigate(i,guideClose.x,guideClose.y)==i);
        for(const char* line:guidePages[i].lines)assert(vi::width(line,2)<=636);
    }
    assert(!viewport.contains(100,80));
    genie::SlpFrame f;
    f.width=65;f.height=33;f.rgba.resize(65*33*4);
    for(int y=0;y<33;++y)for(int x=0;x<65;++x)
        if(std::abs(x-32)+2*std::abs(y-16)<=32)f.rgba[4*(y*65+x)+3]=255;
    assert(terrain::isFlatDiamond(f));
    f.rgba[4*(16*65+32)+3]=0; assert(!terrain::isFlatDiamond(f));
    f.rgba[4*(16*65+32)+3]=255; f.rgba[3]=255; assert(!terrain::isFlatDiamond(f));
    f.rgba[3]=0;f.rgba.pop_back(); assert(!terrain::isFlatDiamond(f));
    f.rgba.push_back(0);f.width=64; assert(!terrain::isFlatDiamond(f));
    std::cout<<"53 distinct command targets and five flat-diamond cases passed\n";
}
