#include "library_ui.h"
#include <cassert>
#include <cstring>
#include <iostream>
using namespace aoe::library_ui;
Action tap(State state,Rect r){return hit(state,r.x+1,r.y+1,r.x+r.w-1,r.y+r.h-1);}
int main(){
    State empty;empty.showEmptyImport=true;
    assert(tap(empty,importButton)==Action::Import&&tap(empty,emptyImport)==Action::Import);
    assert(tap(empty,playButton)==Action::Play&&tap(empty,filesButton)==Action::None);
    assert(tap(empty,viewButton)==Action::None&&tap(empty,exploreButton)==Action::None);
    State busy=empty;busy.busy=true;
    for(auto r:{importButton,emptyImport,filesButton,exploreButton,viewButton,previousButton,nextButton,rescanButton,mapsButton,compareButton})
        assert(tap(busy,r)==Action::None);
    assert(tap(busy,playButton)==Action::Play);
    State noMaps=empty;noMaps.ready=true;
    assert(tap(noMaps,filesButton)==Action::Files&&tap(noMaps,nextButton)==Action::None&&tap(noMaps,mapsButton)==Action::None);
    State maps;maps.ready=maps.hasMap=maps.preview=maps.standalone=maps.campaign=maps.next=true;
    assert(tap(maps,filesButton)==Action::Files&&tap(maps,viewButton)==Action::View);
    assert(tap(maps,exploreButton)==Action::Explore&&tap(maps,standaloneButton)==Action::Standalone);
    assert(tap(maps,compareButton)==Action::None);
    maps.canCompare=true;assert(tap(maps,compareButton)==Action::CompareMap);
    assert(tap(maps,campaignButton)==Action::Campaign&&tap(maps,nextButton)==Action::Next&&tap(maps,mapsButton)==Action::BrowseMaps);
    assert(tap(maps,previousButton)==Action::None);
    maps.previous=true;maps.next=false;
    assert(tap(maps,previousButton)==Action::Previous&&tap(maps,nextButton)==Action::None);
    assert(tap(maps,emptyImport)==Action::None);
    assert(hit(maps,importButton.x,importButton.y,playButton.x,playButton.y)==Action::None);
    empty.canRescan=true;assert(tap(empty,rescanButton)==Action::Rescan);
    Transfer t;
    assert(!t.busy()&&std::strstr(status(t,false,false,false,false),"Chưa có dữ liệu"));
    assert(std::strcmp(status(t,true,false,false,false),"Đã lưu dữ liệu")==0);
    assert(std::strstr(status(t,true,true,false,false),"Đang quét"));
    assert(std::strstr(status(t,true,false,true,false,true),"một phần"));
    assert(std::strstr(status(t,true,false,false,true),"Quét thất bại"));
    t.phase=TransferPhase::Copying;t.bytes=42*1024*1024;t.files=19;
    assert(t.busy()&&std::strstr(status(t,false,false,false,false),"Đang sao chép"));
    t.phase=TransferPhase::Checking;assert(t.busy()&&std::strstr(status(t,true,false,false,false),"Đang kiểm tra"));
    t.phase=TransferPhase::Failed;assert(!t.busy()&&std::strstr(status(t,true,true,false,false),"giữ dữ liệu cũ"));
    assert(std::strcmp(status(t,false,false,false,false),"Nhập thất bại, chưa có dữ liệu")==0);
    t.phase=TransferPhase::Canceled;assert(std::strstr(status(t,true,false,true,false),"giữ dữ liệu cũ"));
    std::cout<<"Library UI: empty/import/copy/check/failure/navigation states passed\n";
}
