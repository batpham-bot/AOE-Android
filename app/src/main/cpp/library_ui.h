#pragma once
#include "prototype_ui.h"
#include <cstdint>

namespace aoe::library_ui {
using prototype_ui::Rect;
enum class TransferPhase { Idle, Copying, Checking, Failed, Canceled };
struct Transfer {
    TransferPhase phase=TransferPhase::Idle;
    std::uint64_t bytes=0;
    unsigned files=0;
    bool busy()const{return phase==TransferPhase::Copying||phase==TransferPhase::Checking;}
};
inline const char* status(const Transfer& t,bool stored,bool scanning,bool ready,bool failed,bool partial=false){
    switch(t.phase){
        case TransferPhase::Copying:return "Đang sao chép dữ liệu";
        case TransferPhase::Checking:return "Đang kiểm tra tệp đã chép";
        case TransferPhase::Failed:return stored?"Nhập thất bại, giữ dữ liệu cũ":"Nhập thất bại, chưa có dữ liệu";
        case TransferPhase::Canceled:return stored?"Đã hủy nhập, giữ dữ liệu cũ":"Đã hủy nhập";
        default:break;
    }
    if(scanning)return "Đang quét tệp";
    if(failed)return "Quét thất bại, vẫn giữ dữ liệu";
    if(ready)return partial?"Đã kiểm tra một phần dữ liệu":"Đã kiểm tra dữ liệu";
    if(stored)return "Đã lưu dữ liệu";
    return "Chưa có dữ liệu, không bắt buộc nhập";
}
enum class Action { None, Import, Files, Explore, View, Play, Standalone, Campaign, Previous, Next, Rescan, BrowseMaps, CompareMap };
inline constexpr Rect importButton{204,7,166,40},exploreButton{380,7,150,40},
    viewButton{540,7,230,40},playButton{780,7,166,40};
inline constexpr Rect filesButton{710,91,220,38};
inline constexpr Rect standaloneButton{22,390,220,38},campaignButton{22,434,220,38};
inline constexpr Rect mapsButton{254,494,210,40},compareButton{474,494,232,40};
inline constexpr Rect previousButton{22,494,220,40},nextButton{718,494,220,40};
inline constexpr Rect emptyImport{210,267,300,48},rescanButton{210,329,300,48};
struct State {
    bool busy=false,ready=false,hasMap=false,preview=false,standalone=false,campaign=false,
        previous=false,next=false,canRescan=false,showEmptyImport=false,canCompare=false;
};
inline Action hit(const State& s,int dx,int dy,int x,int y){
    auto in=[&](Rect r){return r.contains(dx,dy)&&r.contains(x,y);};
    if(in(playButton))return Action::Play;
    if(s.busy)return Action::None;
    if(in(importButton)||(s.showEmptyImport&&in(emptyImport)))return Action::Import;
    if(s.canRescan&&in(rescanButton))return Action::Rescan;
    if(s.ready&&in(filesButton))return Action::Files;
    if(s.preview&&in(exploreButton))return Action::Explore;
    if(s.preview&&in(viewButton))return Action::View;
    if(s.standalone&&in(standaloneButton))return Action::Standalone;
    if(s.campaign&&in(campaignButton))return Action::Campaign;
    if(s.hasMap&&in(mapsButton))return Action::BrowseMaps;
    if(s.preview&&s.canCompare&&in(compareButton))return Action::CompareMap;
    if(s.previous&&in(previousButton))return Action::Previous;
    if(s.next&&in(nextButton))return Action::Next;
    return Action::None;
}
} // namespace aoe::library_ui
