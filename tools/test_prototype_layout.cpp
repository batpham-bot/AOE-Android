#include "prototype_ui.h"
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
            assert(actions.emplace(c.data[j].action).second);
            assert(!viewport.contains(r.x,r.y));
        }
        assert(actionHit(page,480,250)==nullptr);
    }
    assert(actions.size()==39);
    assert(!viewport.contains(mapButton.x,mapButton.y));
    assert(viewport.contains(minimap.x,minimap.y));
    assert(viewport.contains(minimap.x+minimap.w-1,minimap.y+minimap.h-1));

    for(unsigned i=0;i<3;++i){
        const auto d=difficultyRect(i);
        assert(missionPanel.contains(d.x,d.y)&&missionPanel.contains(d.x+d.w-1,d.y+d.h-1));
        assert(difficultyHit(d.x+d.w/2,d.y+d.h/2)==int(i));
        assert(difficultyHit(d.x+d.w,d.y)==-1 && missionHit(d.x,d.y)==-1);
        const auto row=missionRow(i);
        assert(missionPanel.contains(row.x,row.y)&&missionHit(row.x+5,row.y+5)==int(i));
        assert(missionHit(row.x,row.y+row.h)==-1);
    }
    assert(missionHit(missionCancel.x,missionCancel.y)==-1);

    for(auto rect:{guidePrev,guideNext,guideClose}){
        assert(guidePanel.contains(rect.x,rect.y)&&guidePanel.contains(rect.x+rect.w-1,rect.y+rect.h-1));
    }
    for(unsigned i=0;i<guidePages.size();++i){
        assert(guideNavigate(i,guidePrev.x,guidePrev.y)==(i?i-1:i));
        assert(guideNavigate(i,guideNext.x,guideNext.y)==std::min<unsigned>(i+1,guidePages.size()-1));
        assert(guideNavigate(i,guideClose.x,guideClose.y)==i);
        for(const char* line:guidePages[i].lines)assert(std::char_traits<char>::length(line)*8<=636);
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
    std::cout<<"39 command targets and five flat-diamond cases passed\n";
}
