#include "rts_session_clock.h"
#include "rts_match.h"
#include "field_interaction.h"
#include <cassert>
#include <iostream>
using namespace aoe::rts;

static int advance(SessionClock& clock,std::uint32_t now,bool blocked,Match& m){
    clock.frame(now,blocked);int count=0;
    while(clock.consume(step)){m.tick();++count;}
    return count;
}
static void interruption(bool focusFirst){
    Match m;m.autoOpponent=false;
    const auto id=m.units.front().id;const auto start=m.cell(*m.unit(id));
    assert(m.move(id,{10,7})==Result::Ok);
    SessionClock clock(1000);
    assert(advance(clock,1050,false,m)==1);
    const auto elapsed=m.elapsed;const float x=m.unit(id)->x,y=m.unit(id)->y;
    assert(clock.lifecycle(SessionEvent::FocusLost,1075));
    assert(!clock.lifecycle(SessionEvent::Background,1080));
    assert(!clock.lifecycle(SessionEvent::Background,1081));
    // SDL may suspend its event loop entirely; do not run even if a frame is attempted.
    assert(advance(clock,25000,false,m)==0&&m.elapsed==elapsed);
    // Test both delivery orders, including duplicate focus/foreground signals.
    const auto first=focusFirst?SessionEvent::FocusGained:SessionEvent::Foreground;
    const auto second=focusFirst?SessionEvent::Foreground:SessionEvent::FocusGained;
    assert(!clock.lifecycle(first,26000)&&clock.suspended());
    assert(!clock.lifecycle(first,26001)&&clock.suspended());
    assert(advance(clock,27000,false,m)==0&&m.elapsed==elapsed);
    assert(!clock.lifecycle(second,40000)&&!clock.suspended());
    assert(advance(clock,40000,false,m)==0);
    assert(m.unit(id)->x==x&&m.unit(id)->y==y);
    assert(advance(clock,40050,false,m)==1);
    for(unsigned i=1;i<=10;++i)advance(clock,40050+50*i,false,m);
    assert(m.elapsed>elapsed&&(!same(start,m.cell(*m.unit(id)))||m.unit(id)->x!=x||m.unit(id)->y!=y));
}
static void manualAndLibrary(){
    Match m;m.autoOpponent=false;SessionClock clock(0);
    bool playerPaused=true;
    assert(advance(clock,100,playerPaused,m)==0);
    assert(clock.lifecycle(SessionEvent::FocusLost,110));
    assert(!clock.lifecycle(SessionEvent::FocusGained,10000));
    assert(!clock.suspended());
    // A manually paused or loaded match does not unexpectedly start.
    assert(advance(clock,10100,playerPaused,m)==0&&m.elapsed==0);
    playerPaused=false;clock.rebase(10100);
    assert(advance(clock,10150,playerPaused,m)==1);
    // Library, guide, and modal views block simulation independently.
    bool inLibrary=true;
    assert(advance(clock,10200,playerPaused||inLibrary,m)==0);
    assert(clock.lifecycle(SessionEvent::Background,10300));
    assert(!clock.lifecycle(SessionEvent::Foreground,90000));
    assert(advance(clock,90050,playerPaused||inLibrary,m)==0);
    inLibrary=false;
    assert(advance(clock,90100,playerPaused||inLibrary,m)==1);
    assert(m.elapsed==2);
}
int main(){
    interruption(true);interruption(false);manualAndLibrary();
    // A focus-only interruption (e.g. a system dialog) also recovers.
    Match m;m.autoOpponent=false;SessionClock clock(1000);
    assert(clock.lifecycle(SessionEvent::FocusLost,1100));
    assert(!clock.lifecycle(SessionEvent::FocusGained,30000));
    assert(advance(clock,30000,false,m)==0);
    assert(advance(clock,30050,false,m)==1);
    // uint32 timer wrap shouldn't be mistaken for a long suspension.
    SessionClock wrap(0xfffffff0u);
    assert(advance(wrap,34,false,m)==1);
    namespace ui=aoe::prototype_ui;namespace f=aoe::field_ui;
    const auto r=ui::resumeButton;
    assert(ui::viewport.contains(r.x,r.y)&&ui::viewport.contains(r.x+r.w-1,r.y+r.h-1));
    assert(!ui::minimap.contains(r.x,r.y)&&!ui::placementPanel.contains(r.x,r.y));
    assert(f::worldHit(r.x,r.y,false,false)&&!f::worldHit(r.x,r.y,false,true));
    assert(f::sameTarget(r,r.x+2,r.y+2,r.x+10,r.y+10));
    std::cout<<"Lifecycle: background/focus ordering, resume movement, manual pause, modal views, elapsed time and resume target passed\n";
}
