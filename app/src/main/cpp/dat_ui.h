#pragma once
#include "classic_database.h"
#include "audit_ui.h"

namespace aoe::dat_ui {
using prototype_ui::Rect;
enum class Tab { Overview, Terrain, Civs, Units, Techs, Effects };
inline constexpr std::array<const char*,6> tabs{"Tổng quan","Địa hình","Nhóm dữ liệu","Đơn vị","Công nghệ","Hiệu ứng"};
inline constexpr Rect groupPrev{24,108,175,34},groupNext{761,108,175,34};
inline constexpr Rect terrainRow(unsigned i){return audit_ui::row(i);}
inline constexpr Rect unitRow(unsigned i){return {24,150+47*int(i),912,44};}
inline constexpr Rect coverageRow(unsigned i){return {24,247+39*int(i),912,36};}
inline constexpr std::size_t pages(std::size_t n,unsigned size){return std::max<std::size_t>(1,n/size+(n%size!=0));}
struct State {
    Tab tab=Tab::Overview;
    std::size_t page=0,civ=0,detail=audit_ui::noIndex,detailPage=0;
    void select(Tab t){tab=t;page=0;detail=audit_ui::noIndex;detailPage=0;}
    void group(std::size_t n){civ=n;page=0;detail=audit_ui::noIndex;detailPage=0;}
};
inline constexpr unsigned pageSize(Tab t){return t==Tab::Units?6:7;}
inline const char* sectionName(classic_db::Section s){
    using S=classic_db::Section;
    switch(s){case S::Prefix:return "Danh mục";case S::Terrain:return "Địa hình";case S::MapDefinitions:return "Định nghĩa bản đồ";
    case S::Effects:return "Hiệu ứng";case S::Civilizations:return "Nhóm dữ liệu";case S::Units:return "Đơn vị";
    case S::Technologies:return "Công nghệ";case S::End:return "Cuối tệp";case S::Complete:return "Hoàn tất";}
    return "";
}
}
