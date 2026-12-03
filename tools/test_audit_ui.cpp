#include "audit_ui.h"
#include "dat_ui.h"
#include "vietnamese_text.h"
#include <cassert>
#include <iostream>
using namespace aoe::audit_ui;
int main(){
    std::vector<FileCheck> files;
    for(auto kind:{FileKind::Dat,FileKind::Drs,FileKind::Scenario,FileKind::Campaign,
        FileKind::Wave,FileKind::Midi,FileKind::Ai,FileKind::Per,FileKind::OtherAudio}){
        FileCheck e;e.kind=kind;
        e.state=kind==FileKind::Dat?FileState::Partial:kind==FileKind::OtherAudio?FileState::Auxiliary:FileState::Checked;
        files.push_back(e);
    }
    assert(fileRows(files,FileFilter::All).size()==9);
    assert((fileRows(files,FileFilter::Issues)==std::vector<std::size_t>{0,8}));
    assert((fileRows(files,FileFilter::Maps)==std::vector<std::size_t>{2,3}));
    assert((fileRows(files,FileFilter::Audio)==std::vector<std::size_t>{4,5,8}));
    assert((fileRows(files,FileFilter::Scripts)==std::vector<std::size_t>{6,7}));
    auto all=fileRows(files,FileFilter::All);
    assert(pages(0)==1&&pages(7)==1&&pages(8)==2&&at(all,1,1)==8);
    assert(at(all,1,2)==noIndex&&at(all,42,0)==noIndex&&at(all,0,rowsPerPage)==noIndex);
    std::vector<ScenarioEntry> maps(4);
    maps[0].objectsValid=true;maps[2].member=1;maps[2].objectsValid=true;maps[3].member=2;
    assert((mapRows(maps,MapFilter::Standalone)==std::vector<std::size_t>{0,1}));
    assert((mapRows(maps,MapFilter::Campaign)==std::vector<std::size_t>{2,3}));
    assert((mapRows(maps,MapFilter::ObjectsMissing)==std::vector<std::size_t>{1,3}));
    const std::vector<MediaReference> refs{{MediaKind::Slp,100,0},{MediaKind::Slp,200,1},{MediaKind::Wav,100,2,1}};
    assert((refRows(refs,RefFilter::Missing)==std::vector<std::size_t>{0}));
    assert((refRows(refs,RefFilter::Multiple)==std::vector<std::size_t>{2}));
    assert((refRows(refs,RefFilter::BadHeader)==std::vector<std::size_t>{2}));
    assert((refRows(refs,RefFilter::Slp)==std::vector<std::size_t>{0,1}));
    for(unsigned i=0;i<rowsPerPage;++i){
        const auto r=row(i);
        assert(r.x>=0&&r.y>=105&&r.x+r.w<=960&&r.y+r.h<443);
        assert(matchingRow(r.x,r.y,r.x+r.w-1,r.y+r.h-1)==int(i));
        assert(matchingRow(r.x,r.y,r.x+r.w,r.y)==-1);
        if(i)assert(matchingRow(row(i-1).x,row(i-1).y,r.x,r.y)==-1);
    }
    auto filterLabels=[](const auto& names){
        for(unsigned i=0;i<names.size();++i){
            const auto r=filters(i,unsigned(names.size()));
            assert(r.y>=55&&r.y+r.h<row(0).y&&r.x+r.w<=960);
            assert(matchingFilter(names.size(),r.x,r.y,r.x+r.w-1,r.y+r.h-1)==int(i));
            assert(matchingFilter(names.size(),r.x,r.y,r.x+r.w,r.y)==-1);
            assert(aoe::vi::width(names[i],2)<=r.w-10);
        }
    };
    filterLabels(fileNames);filterLabels(mapNames);filterLabels(refNames);filterLabels(aoe::dat_ui::tabs);
    assert(prev.y>row(6).y+row(6).h&&next.x>=prev.x+prev.w);
    assert(matchingFilter(0,0,0,0,0)==-1);
    for(auto state:{FileState::Checked,FileState::Partial,FileState::Unsupported,FileState::Auxiliary,FileState::TooLarge,FileState::ReadError})
        assert(aoe::vi::width(stateName(state),1)<=189);
    std::cout<<"Audit UI: file/map/reference filtering, bounded pagination, same-target touch, empty results and Vietnamese label widths passed\n";
}
