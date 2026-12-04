#pragma once
#include "prototype_ui.h"
#include <optional>
#include <string>

namespace aoe::rts::report_ui {
using prototype_ui::Rect;
enum class Tab : unsigned { Income, Expenses, Military };
inline constexpr unsigned rowCount=8;
inline constexpr std::array<const char*,3> tabs{"Thu nhập","Chi tiêu","Quân sự"};
inline constexpr Rect panel{94,76,772,370},close{690,405,156,32},review{302,327,358,34};
inline constexpr Rect tab(unsigned i){return {114+245*int(i),121,235,34};}
inline constexpr Rect row(unsigned i){return {114,183+26*int(i),732,24};}
inline constexpr std::array<const char*,4> materials{"Gỗ","Kim loại","Đá","Tiếp tế"};
inline constexpr std::array<const char*,8> military{
    "Đơn vị huấn luyện","Đơn vị đã mất","Hạ quân địch","Công trình hoàn thành",
    "Công trình đã mất","Phá công trình địch","Sát thương thực tế","Nghiên cứu hoàn thành"};
inline std::string label(Tab page,unsigned i){
    if(i>=rowCount)return {};
    if(page==Tab::Military)return military[i];
    const char* prefix=page==Tab::Income?(i<4?"Thu thập: ":"Đổi nhận: "):(i<4?"Đã trả: ":"Hoàn phí: ");
    return std::string(prefix)+materials[i%4];
}
inline std::optional<std::uint64_t> value(const Match& m,Tab page,unsigned i,int owner){
    if(i>=rowCount||owner<0||owner>1||(owner==1&&!m.result))return {};
    const auto& stats=m.teams[owner].stats;
    if(page==Tab::Military)return stats.get(Stat::Trained,i);
    if(page==Tab::Income)return stats.get(i<4?Stat::Delivered:Stat::TradeIn,i%4);
    return stats.get(i<4?Stat::Paid:Stat::Refunded,i%4);
}
inline std::string coverage(const Match& m){
    return m.statsSince?"Tính từ "+std::to_string((m.statsSince-1)/hz)+" giây (bản lưu cũ)":"Tính từ đầu trận";
}
} // namespace aoe::rts::report_ui
