#include "vietnamese_text.h"
#include "prototype_ui.h"
#include "rts_match.h"
#include "rts_formation.h"
#include "rts_groups.h"
#include "rts_command_ui.h"
#include <zlib.h>
#include <cassert>
#include <iostream>
using namespace aoe;
namespace fd=font_data;
template<std::size_t N> void checkAtlas(const std::uint8_t (&packed)[N],int w,int h,int cw,int ch,int size){
    std::vector<std::uint8_t> pixels(w*h);
    uLongf length=pixels.size();
    assert(uncompress(pixels.data(),&length,packed,N)==Z_OK&&length==pixels.size());
    const auto vietnamese=vi::decode("aàáảãạăằắẳẵặâầấẩẫậeèéẻẽẹêềếểễệiìíỉĩịoòóỏõọôồốổỗộơờớởỡợuùúủũụưừứửữựyỳýỷỹỵđAÀÁẢÃẠĂẰẮẲẴẶÂẦẤẨẪẬEÈÉẺẼẸÊỀẾỂỄỆIÌÍỈĨỊOÒÓỎÕỌÔỒỐỔỖỘƠỜỚỞỠỢUÙÚỦŨỤƯỪỨỬỮỰYỲÝỶỸỴĐ");
    assert(vietnamese.size()==146);
    for(auto cp:vietnamese){
        auto i=vi::glyph(cp);
        assert(fd::codepoints[i]==cp&&vi::advances(size)[i]>0);
        unsigned ink=0;
        for(int y=0;y<ch;++y)for(int x=0;x<cw;++x)
            ink+=pixels[(i/16*ch+y)*w+(i%16*cw+x)];
        assert(ink>0);
    }
}
int main(){
    checkAtlas(fd::pixels0,fd::w0,fd::h0,fd::cellW0,fd::cellH0,1);
    checkAtlas(fd::pixels1,fd::w1,fd::h1,fd::cellW1,fd::cellH1,2);
    checkAtlas(fd::pixels2,fd::w2,fd::h2,fd::cellW2,fd::cellH2,3);
    assert(vi::decode("Tiếng Việt")==vi::decode("Tie\u0302\u0301ng Vie\u0323\u0302t"));
    assert(vi::decode("ặ ậ ợ ự")==vi::decode("a\u0323\u0306 a\u0323\u0302 o\u031b\u0323 u\u031b\u0323"));
    assert(vi::decode("\xff").front()==vi::missing);
    assert(vi::decode("\xf0\x80\x80\x80").front()==vi::missing);
    assert(vi::glyph(0x1f600)==vi::glyph(vi::missing));
    auto sample=vi::decode("Nghiên cứu và xây dựng");
    auto shortened=vi::shorten(sample,2,60);
    assert(shortened.back()==0x2026&&vi::width(shortened,2)<=60);
    assert(vi::shorten(sample,2,0).empty());
    using namespace prototype_ui;
    for(unsigned i=0;i<pageNames.size();++i){
        assert(vi::width(pageNames[i],2)<=tabRect(i).w-10);
        const auto c=commands(static_cast<Page>(i));
        for(unsigned j=0;j<c.count;++j)assert(vi::width(c.data[j].label,1)<=actionRect(j,c.count).w-10);
    }
    assert(vi::width("Xác nhận hủy",1)<=actionRect(5,commands(Page::Build).count).w-10);
    assert(vi::width("Quân bị thương",2)<=armyWounded.w-10);
    assert(vi::width("Chọn loại",2)<=armySelect(0).w-10);
    for(auto stance:{rts::Stance::Defensive,rts::Stance::Assault,rts::Stance::Passive})
        assert(vi::width(rts::stanceName(stance),2)<=armyDefensive.w-10);
    for(auto formation:{rts::Formation::Compact,rts::Formation::Line,rts::Formation::Column})
        assert(vi::width(rts::formationButtonLabel(formation),1)<=actionRect(6,commands(Page::Squads).count).w-10);
    for(unsigned slot=0;slot<3;++slot)assert(vi::width(rts::groupRecallLabel(slot,60),1)<=actionRect(slot*2+1,commands(Page::Squads).count).w-10);
    for(const auto* label:{"Còn 12 giây","Hết chỗ dân","Tắc lối ra","Chờ xuất quân","Chưa xây xong","Chờ khoảng 24 giây"})
        assert(vi::width(label,1)<=queueSlot(0,0).w-10);
    for(const auto& p:guidePages){
        assert(vi::width(p.title,3)<=520);
        for(const auto* line:p.lines)assert(vi::width(line,2)<=636);
    }
    for(auto m:{rts::Mission::Outpost,rts::Mission::SupplyCrossing,rts::Mission::HoldRelay}){
        assert(vi::width(rts::missionName(m),2)<=144);
        assert(vi::width(rts::missionGoal(m),2)<=310);
    }
    std::cout<<"Vietnamese UTF-8: 146 vowel/letter glyphs at three sizes, composition, invalid input, clipping and UI widths passed\n";
}
