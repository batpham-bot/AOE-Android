#pragma once
#include "prototype_ui.h"
#include "resource_inventory.h"
#include <algorithm>

namespace aoe::audit_ui {
using prototype_ui::Rect;
using namespace inventory;
inline constexpr unsigned rowsPerPage=7;
inline constexpr Rect filters(unsigned i,unsigned n){
    const int step=912/int(n);
    return {24+int(i)*step,61,step-6,40};
}
inline constexpr Rect row(unsigned i){return {24,112+46*int(i),912,43};}
inline constexpr Rect prev{24,466,208,50},next{728,466,208,50};
inline constexpr std::size_t noIndex=std::size_t(-1);
inline std::size_t pages(std::size_t n){return std::max<std::size_t>(1,n/rowsPerPage+(n%rowsPerPage!=0));}
inline std::size_t at(const std::vector<std::size_t>& ids,std::size_t page,unsigned slot){
    if(slot>=rowsPerPage||page>=pages(ids.size()))return noIndex;
    const auto i=page*rowsPerPage+slot;
    return i<ids.size()?ids[i]:noIndex;
}
inline int matchingRow(int dx,int dy,int x,int y){
    for(unsigned i=0;i<rowsPerPage;++i)if(row(i).contains(dx,dy)&&row(i).contains(x,y))return int(i);
    return -1;
}
inline int matchingFilter(unsigned n,int dx,int dy,int x,int y){
    if(!n||n>7)return -1;
    for(unsigned i=0;i<n;++i)if(filters(i,n).contains(dx,dy)&&filters(i,n).contains(x,y))return int(i);
    return -1;
}
enum class FileFilter { All, Issues, Dat, Drs, Maps, Audio, Scripts };
enum class MapFilter { All, Standalone, Campaign, ObjectsMissing };
enum class RefFilter { All, Missing, Multiple, Slp, Wav, BadHeader };
inline constexpr std::array<const char*,7> fileNames{"Tất cả","Cần xem","DAT","DRS","Bản đồ","Âm thanh","AI/PER"};
inline constexpr std::array<const char*,4> mapNames{"Tất cả","SCN/SCX","CPN/CPX","Thiếu đối tượng"};
inline constexpr std::array<const char*,6> refNames{"Tất cả","Chưa thấy","Trùng mã","SLP","WAV","Lỗi tiêu đề"};
inline constexpr const char* stateName(FileState state){
    switch(state){
        case FileState::Checked:return "Đã kiểm tra";
        case FileState::Partial:return "Một phần";
        case FileState::Unsupported:return "Không hỗ trợ/lỗi";
        case FileState::Auxiliary:return "Chưa đọc định dạng";
        case FileState::TooLarge:return "Quá giới hạn";
        case FileState::ReadError:return "Lỗi đọc";
    }
    return "Chưa rõ";
}
inline constexpr const char* detailName(Detail d){
    switch(d){
        case Detail::Catalog:return "Danh mục";
        case Detail::Database:return "Khối DAT qua cuối tệp";
        case Detail::Media:return "Tiêu đề SLP/WAV";
        case Detail::Maps:return "Bản đồ";
        case Detail::Objects:return "Vùng đối tượng";
        case Detail::Preview:return "Có thể nghe";
        case Detail::Events:return "Luồng sự kiện";
        case Detail::Lines:return "Dòng có nội dung";
        default:return "";
    }
}
inline std::vector<std::size_t> fileRows(const std::vector<FileCheck>& entries,FileFilter f){
    std::vector<std::size_t> ids;
    for(std::size_t i=0;i<entries.size();++i){
        const auto& e=entries[i];
        bool keep=false;
        switch(f){
            case FileFilter::All:keep=true;break;
            case FileFilter::Issues:keep=e.state!=FileState::Checked;break;
            case FileFilter::Dat:keep=e.kind==FileKind::Dat;break;
            case FileFilter::Drs:keep=e.kind==FileKind::Drs;break;
            case FileFilter::Maps:keep=e.kind==FileKind::Scenario||e.kind==FileKind::Campaign;break;
            case FileFilter::Audio:keep=e.kind==FileKind::Wave||e.kind==FileKind::Midi||e.kind==FileKind::OtherAudio;break;
            case FileFilter::Scripts:keep=e.kind==FileKind::Ai||e.kind==FileKind::Per;break;
        }
        if(keep)ids.push_back(i);
    }
    return ids;
}
inline std::vector<std::size_t> mapRows(const std::vector<ScenarioEntry>& entries,MapFilter f){
    std::vector<std::size_t> ids;
    for(std::size_t i=0;i<entries.size();++i){
        const auto& e=entries[i];
        if(f==MapFilter::All||(f==MapFilter::Standalone&&!e.member)||(f==MapFilter::Campaign&&e.member)||
           (f==MapFilter::ObjectsMissing&&!e.objectsValid))ids.push_back(i);
    }
    return ids;
}
inline std::vector<std::size_t> refRows(const std::vector<MediaReference>& entries,RefFilter f){
    std::vector<std::size_t> ids;
    for(std::size_t i=0;i<entries.size();++i){
        const auto& e=entries[i];
        if(f==RefFilter::All||(f==RefFilter::Missing&&!e.copies)||(f==RefFilter::Multiple&&e.copies>1)||
           (f==RefFilter::BadHeader&&e.invalidCopies)||(f==RefFilter::Slp&&e.kind==MediaKind::Slp)||(f==RefFilter::Wav&&e.kind==MediaKind::Wav))ids.push_back(i);
    }
    return ids;
}
}
