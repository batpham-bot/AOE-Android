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
    for(auto r:{importButton,emptyImport,filesButton,exploreButton,viewButton,previousButton,nextButton,rescanButton})
        assert(tap(busy,r)==Action::None);
    assert(tap(busy,playButton)==Action::Play);
    State noMaps=empty;noMaps.ready=true;
    assert(tap(noMaps,filesButton)==Action::Files&&tap(noMaps,nextButton)==Action::None);
    State maps;maps.ready=maps.hasMap=maps.preview=maps.standalone=maps.campaign=maps.next=true;
    assert(tap(maps,filesButton)==Action::Files&&tap(maps,viewButton)==Action::View);
    assert(tap(maps,exploreButton)==Action::Explore&&tap(maps,standaloneButton)==Action::Standalone);
    assert(tap(maps,campaignButton)==Action::Campaign&&tap(maps,nextButton)==Action::Next);
    assert(tap(maps,previousButton)==Action::None);
    maps.previous=true;maps.next=false;
    assert(tap(maps,previousButton)==Action::Previous&&tap(maps,nextButton)==Action::None);
    assert(tap(maps,emptyImport)==Action::None);
    assert(hit(maps,importButton.x,importButton.y,playButton.x,playButton.y)==Action::None);
    empty.canRescan=true;assert(tap(empty,rescanButton)==Action::Rescan);
    Transfer t;
    assert(!t.busy()&&std::strstr(status(t,false,false,false,false),"NO LOCAL DATA"));
    assert(std::strcmp(status(t,true,false,false,false),"LOCAL DATA STORED")==0);
    assert(std::strstr(status(t,true,true,false,false),"SCANNING"));
    assert(std::strstr(status(t,true,false,true,false,true),"PARTIAL"));
    assert(std::strstr(status(t,true,false,false,true),"SCAN FAILED"));
    t.phase=TransferPhase::Copying;t.bytes=42*1024*1024;t.files=19;
    assert(t.busy()&&std::strstr(status(t,false,false,false,false),"COPYING"));
    t.phase=TransferPhase::Checking;assert(t.busy()&&std::strstr(status(t,true,false,false,false),"CHECKING"));
    t.phase=TransferPhase::Failed;assert(!t.busy()&&std::strstr(status(t,true,true,false,false),"PREVIOUS DATA KEPT"));
    assert(std::strstr(status(t,false,false,false,false),"NO LOCAL DATA"));
    t.phase=TransferPhase::Canceled;assert(std::strstr(status(t,true,false,true,false),"PREVIOUS DATA KEPT"));
    std::cout<<"Library UI: empty/import/copy/check/failure/navigation states passed\n";
}
