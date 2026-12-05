#pragma once
#include <array>
#include <cstddef>
#include "rts_match.h"

namespace aoe::prototype_ui {
// Logical-pixel layout shared by drawing and touch dispatch.
struct Rect {
    int x,y,w,h;
    constexpr bool contains(int px,int py) const {
        return px>=x && px<x+w && py>=y && py<y+h;
    }
};
inline constexpr Rect viewport{22,99,916,347};
inline constexpr Rect minimap{756,334,182,112};
inline constexpr Rect mapButton{796,5,142,36};
inline constexpr Rect resumeButton{746,107,184,36};
inline constexpr Rect commandPanel{0,450,960,90};
// Placement preview occupies a small, non-overlapping corner of the world.
inline constexpr Rect placementPanel{28,105,408,72};
inline constexpr Rect placementConfirm{36,139,190,30},placementCancel{236,139,192,30};
inline constexpr Rect restartOffer{302,278,174,42},nextMission{486,278,174,42};
inline constexpr Rect missionPanel{152,54,656,392},missionCancel{636,374,152,42};
inline constexpr Rect missionRow(unsigned i){return {172,132+int(i)*39,616,36};}
inline constexpr Rect difficultyRect(unsigned i){return {172+208*int(i),94,200,34};}
inline constexpr unsigned mapCodePlaces[]{100,10,1};
inline constexpr Rect mapCodeDigit(unsigned i){return {358+56*int(i),374,48,42};}
constexpr unsigned nextMapCodeDigit(unsigned code,unsigned i){
    const auto place=mapCodePlaces[i];
    return code/place%10==9?code-9*place:code+place;
}
constexpr int difficultyHit(int x,int y){for(unsigned i=0;i<3;++i)if(difficultyRect(i).contains(x,y))return int(i);return -1;}
constexpr int missionHit(int x,int y){for(unsigned i=0;i<rts::missionCount;++i)if(missionRow(i).contains(x,y))return int(i);return -1;}
inline constexpr Rect restartYes{326,270,138,44},restartNo{496,270,138,44};
inline constexpr Rect producerPanel{88,88,784,366},producerPrev{108,407,150,34},
    producerNext{268,407,150,34},producerClose{702,407,150,34},
    producerPriority{108,363,176,34},producerCancelJob{294,363,176,34},producerPlan{484,407,208,34};
inline constexpr unsigned producersPerPage=4;
inline constexpr Rect armyPanel{88,88,784,366},
    armyWounded{108,337,178,34},armyAll{296,337,174,34},armyRetreat{480,337,172,34},armyHeal{662,337,190,34},
    armyDefensive{108,404,178,34},armyAssault{296,404,178,34},armyPassive{484,404,178,34},armyClose{692,404,160,34};
inline constexpr Rect armyRow(unsigned i){return {108,132+39*int(i),744,35};}
inline constexpr Rect armySelect(unsigned i){auto q=armyRow(i);return {714,q.y+2,134,31};}
constexpr int armyHit(int x,int y){for(unsigned i=0;i<5;++i)if(armySelect(i).contains(x,y))return int(i);return -1;}
inline constexpr Rect economyPanel{100,100,760,330},
    economyIdle{120,136,174,32},economySelected{304,136,174,32},
    economyAllIdle{488,136,164,32},economyQuantity{662,136,178,32},economyClose{690,386,150,32};
inline constexpr Rect economyRow(unsigned i){return {120,180+44*int(i),720,40};}
inline constexpr Rect economyAssign(unsigned i){return {690,economyRow(i).y+4,142,32};}
constexpr int economyHit(int x,int y){for(unsigned i=0;i<4;++i)if(economyAssign(i).contains(x,y))return int(i);return -1;}
inline constexpr Rect producerRow(unsigned i){return {108,142+49*int(i),744,44};}
inline constexpr Rect producerName(unsigned i){const auto q=producerRow(i);return {q.x,q.y,234,q.h};}
inline constexpr Rect queueSlot(unsigned row,unsigned slot){return {350+166*int(slot),producerRow(row).y+4,158,36};}
constexpr int producerSlotHit(unsigned row,int x,int y){
    if(row>=producersPerPage)return -1;
    for(unsigned slot=0;slot<3;++slot)if(queueSlot(row,slot).contains(x,y))return int(slot);
    return -1;
}
constexpr int producerHit(int x,int y){for(unsigned i=0;i<producersPerPage;++i)if(producerRow(i).contains(x,y))return int(i);return -1;}
// A non-destructive in-match help overlay; navigation uses the same
// rectangles for drawing and touch dispatch.
inline constexpr Rect guidePanel{130,100,700,314},guidePrev{154,365,146,36},
    guideNext{310,365,146,36},guideClose{664,365,142,36};
struct GuidePage {const char* title;std::array<const char*,6> lines;};
inline constexpr std::array<GuidePage,7> guidePages{{
    {"Cảm ứng và camera",{{"Chạm vào đơn vị hoặc công trình của bạn để chọn.",
        "Chạm đất để đi, kéo để xem, chụm hai ngón để thu phóng.",
        "Chạm bản đồ nhỏ để di chuyển camera; Bỏ chọn để xem tài nguyên.",
        "Mệnh lệnh > Chọn vùng, kéo khung quanh các đơn vị.",
        "Đội quân > Lập đội để lưu nhóm, Chọn đội để gọi lại.",
        "Trận đấu > Tạm dừng; chạm Tiếp tục trận để chơi."}}},
    {"Kinh tế",{{"Chạm tài nguyên để thu thập; khi cạn, dân tìm nguồn gần cùng loại.",
        "Chạm căn cứ hoặc kho để giao hàng ở đó rồi tiếp tục thu thập.",
        "Kinh tế > Quản lý để xem và phân công công nhân.",
        "Nhà ở tăng chỗ dân; lên cấp 2 để xây trạm đổi và trạm y tế.",
        "Chọn công nhân, loại nhà, chạm đất và xác nhận.",
        "Xây dựng: Gọi dân rảnh sửa hoặc xây; Hủy xây cần xác nhận."}}},
    {"Chiến đấu",{{"Chạm địch đang thấy để đánh. Mất dấu: tới ô thấy lần cuối.",
        "Vừa đi vừa đánh: tấn công kẻ địch dọc đường đi.",
        "Đội quân > Hộ tống: bám theo một đơn vị đồng minh.",
        "Mệnh lệnh > Xếp điểm: chạm các điểm theo thứ tự.",
        "Dừng hủy cả điểm chờ; quân rảnh tự phòng thủ.",
        "Đội quân > Quân đội: đưa quân bị thương tới trạm y tế."}}},
    {"Huấn luyện và nghiên cứu",{{"Xây doanh trại để đào tạo bộ binh và xạ thủ.",
        "Nâng cấp mở khóa xưởng máy và tháp canh.",
        "Huấn luyện giữ trước tài nguyên và chỗ dân số.",
        "Sản xuất: chạm ô lệnh để hủy hoặc đưa lên kế tiếp.",
        "Tập kết: chạm tài nguyên để công nhân mới tự thu thập.",
        "Nghiên cứu > Kế hoạch: xếp nghiên cứu, huấn luyện và xem chi phí."}}},
    {"Nhiệm vụ và lưu trận",{{"Trận đấu > Nhiệm vụ: chọn nhiệm vụ và độ khó.",
        "Dễ: thêm thời gian chuẩn bị trước khi địch đột kích.",
        "Đấu tùy chọn: chạm ba chữ số để chọn mã bản đồ.",
        "Trận đấu > Lưu trận; Tải trận để mở lại.",
        "Mở lại ứng dụng sẽ tải bản tự lưu ở trạng thái tạm dừng.",
        "Dữ liệu mở thư viện kiểm tra chỉ đọc."}}},
    {"Ba đài tín hiệu",{{"Dùng bản đồ nhỏ để tìm ba đài tín hiệu.",
        "Đưa quân chiến đấu đến gần đài; công nhân không chiếm đài.",
        "Giữ ít nhất hai đài trong 30 giây liên tục để thắng.",
        "Có quân địch gần đài sẽ tranh chấp; không đủ hai đài sẽ về 0.",
        "Mỗi độ khó có thành tích riêng; mọi nhiệm vụ đều mở.",
        "Thắng trận tự lưu thời gian tốt nhất vào hồ sơ."}}},
    {"Tốc độ và thống kê",{{"Trận đấu > Tốc độ: đổi 1×, 2× hoặc 0,5×.",
        "Mọi quy tắc dùng giây trong game, không dùng giây thực tế.",
        "Trận đấu > Thống kê: xem thu nhập, chi tiêu và quân sự.",
        "Đối phương chỉ hiện số liệu khi trận kết thúc.",
        "Bản lưu cũ chỉ có số liệu tính từ thời điểm được tải.",
        "Mở bảng sẽ tạm dừng; đóng bảng không bỏ tạm dừng tay."}}}
}};
constexpr unsigned guideNavigate(unsigned page,int x,int y){
    if(guidePrev.contains(x,y)&&page>0)return page-1;
    if(guideNext.contains(x,y)&&page+1<guidePages.size())return page+1;
    return page;
}
enum class Page : unsigned { Orders, Economy, Build, Train, Research, Match, Squads };
enum class Action : unsigned {
    AllGuards,AllCrew,Box,Stop,Return,Pause,Restart,
    Crew,Habitat,Garden,Depot,Yard,MachineShop,Tower,Barrier,
    Guard,Ranger,Rover,Ram,Tier,Power,Armor,Logistics,AttackMove,Save,Load,Sound,Rally,CancelQueue,Missions,IdleCrew,Set1,Recall1,Set2,Recall2,Set3,Recall3,Patrol,Guide,Producers,EconomyManager,ClearSelection,Formation,ArmyManager,SupportBuild,CancelBuild,ResearchManager,Exchange,Clinic,TradeManager,Speed,Statistics,Waypoint,ClearRally,Escort
};
inline constexpr std::array<const char*,7> pageNames{"Mệnh lệnh","Kinh tế","Xây dựng","Huấn luyện","Nghiên cứu","Trận đấu","Đội quân"};
struct Command { const char* label; Action action; };
inline constexpr Command orders[]{{"Toàn quân",Action::AllGuards},{"Mọi công nhân",Action::AllCrew},{"Chọn vùng",Action::Box},
    {"Dừng",Action::Stop},{"Trả hàng",Action::Return},{"Vừa đi vừa đánh",Action::AttackMove},{"Tuần tra",Action::Patrol},{"Xếp điểm",Action::Waypoint},{"Bỏ chọn",Action::ClearSelection}};
inline constexpr Command match[]{{"Tạm dừng",Action::Pause},{"Chơi lại",Action::Restart},{"Lưu trận",Action::Save},{"Tải trận",Action::Load},{"Âm thanh",Action::Sound},{"Nhiệm vụ",Action::Missions},{"Hướng dẫn",Action::Guide},{"Tốc độ",Action::Speed},{"Thống kê",Action::Statistics}};
inline constexpr Command economy[]{{"Công nhân",Action::Crew},{"Nhà ở",Action::Habitat},{"Vườn",Action::Garden},{"Kho hàng",Action::Depot},{"Dân rảnh",Action::IdleCrew},{"Quản lý",Action::EconomyManager},{"Trao đổi",Action::TradeManager}};
inline constexpr Command build[]{{"Doanh trại",Action::Yard},{"Xưởng máy",Action::MachineShop},{"Tháp canh",Action::Tower},{"Hàng rào",Action::Barrier},{"Gọi dân rảnh",Action::SupportBuild},{"Hủy xây",Action::CancelBuild},{"Trạm đổi",Action::Exchange},{"Trạm y tế",Action::Clinic}};
inline constexpr Command train[]{{"Công nhân",Action::Crew},{"Bộ binh",Action::Guard},{"Xạ thủ",Action::Ranger},{"Xe trinh sát",Action::Rover},{"Xe công thành",Action::Ram},{"Tập kết",Action::Rally},{"Hủy lệnh cuối",Action::CancelQueue},{"Sản xuất",Action::Producers},{"Bỏ tập kết",Action::ClearRally}};
inline constexpr Command research[]{{"Nâng cấp",Action::Tier},{"Sức mạnh",Action::Power},{"Giáp",Action::Armor},{"Hậu cần",Action::Logistics},{"Kế hoạch",Action::ResearchManager}};
inline constexpr Command squads[]{{"Lập đội 1",Action::Set1},{"Chọn đội 1",Action::Recall1},
    {"Lập đội 2",Action::Set2},{"Chọn đội 2",Action::Recall2},{"Lập đội 3",Action::Set3},{"Chọn đội 3",Action::Recall3},
    {"Đội hình",Action::Formation},{"Quân đội",Action::ArmyManager},{"Hộ tống",Action::Escort}};
struct Commands {const Command* data; unsigned count;};
template<std::size_t N> constexpr Commands list(const Command (&a)[N]) {
    return {a,static_cast<unsigned>(N)};
}
constexpr Commands commands(Page page) {
    switch(page){
        case Page::Orders:return list(orders);
        case Page::Economy:return list(economy);
        case Page::Build:return list(build);
        case Page::Train:return list(train);
        case Page::Research:return list(research);
        case Page::Match:return list(match);
        case Page::Squads:return list(squads);
    }
    return {nullptr,0};
}
constexpr Rect slot(unsigned i,unsigned n,int y,int height) {
    if(n==0 || i>=n)return {};
    const int left=22+916*int(i)/int(n);
    const int right=22+916*int(i+1)/int(n);
    return {left,y,right-left-(n>=9?4:6),height};
}
constexpr Rect tabRect(unsigned i){return slot(i,pageNames.size(),456,28);}
constexpr Rect actionRect(unsigned i,unsigned n){return slot(i,n,490,44);}
constexpr int tabHit(int x,int y){
    for(unsigned i=0;i<pageNames.size();++i)if(tabRect(i).contains(x,y))return int(i);
    return -1;
}
constexpr const Command* actionHit(Page page,int x,int y){
    const auto c=commands(page);
    for(unsigned i=0;i<c.count;++i)if(actionRect(i,c.count).contains(x,y))return c.data+i;
    return nullptr;
}
} // namespace aoe::prototype_ui
