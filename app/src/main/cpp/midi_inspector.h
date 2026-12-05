#pragma once
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <vector>

namespace aoe::midi {
// Independently validates standard SMF events without interpreting the music.
// Source format: https://midi.org/standard-midi-files (RP-001).
struct Info {
    unsigned format=0,tracks=0,division=0;
    std::size_t events=0;
    std::uint64_t durationMs=0;
    bool previewable=false;
};
inline std::uint32_t be32(const std::uint8_t* p){
    return (std::uint32_t(p[0])<<24)|(std::uint32_t(p[1])<<16)|(std::uint32_t(p[2])<<8)|p[3];
}
inline unsigned be16(const std::uint8_t* p){return (unsigned(p[0])<<8)|p[1];}
inline bool inspect(const std::vector<std::uint8_t>& b,Info& out){
    out={};
    if(b.size()<14||b.size()>16u*1024u*1024u||std::memcmp(b.data(),"MThd",4))return false;
    std::size_t pos=8;
    const auto header=be32(b.data()+4);
    if(header<6||header>b.size()-pos)return false;
    Info i;
    i.format=be16(b.data()+8);i.tracks=be16(b.data()+10);i.division=be16(b.data()+12);
    if(i.format>2||!i.tracks||i.tracks>4096||(i.format==0&&i.tracks!=1)||!i.division)return false;
    const bool smpte=(i.division&0x8000u)!=0;
    if(smpte){
        const auto fps=256-(i.division>>8);
        if((fps!=24&&fps!=25&&fps!=29&&fps!=30)||!(i.division&255))return false;
    }
    pos+=header;
    struct Tempo{std::uint64_t tick;std::uint32_t us;};
    std::vector<Tempo> tempos;
    std::uint64_t maxTick=0;
    bool outOfTempoTrack=false;
    auto var=[&](std::size_t end,std::uint32_t& value){
        value=0;
        for(int j=0;j<4;++j){
            if(pos>=end)return false;
            const auto c=b[pos++];value=(value<<7)|(c&127u);
            if(!(c&128u))return true;
        }
        return false;
    };
    for(unsigned track=0;track<i.tracks;++track){
        if(b.size()-pos<8||std::memcmp(b.data()+pos,"MTrk",4))return false;
        const auto length=be32(b.data()+pos+4);pos+=8;
        if(!length||length>b.size()-pos)return false;
        const auto end=pos+length;
        std::uint64_t tick=0;
        unsigned running=0;
        bool eot=false;
        while(pos<end){
            if(++i.events>500000)return false;
            std::uint32_t delta;
            if(!var(end,delta)||pos>=end||tick+delta>10000000000ull)return false;
            tick+=delta;
            unsigned status=b[pos];
            if(status&128u)++pos;
            else{if(!running)return false;status=running;}
            if(status>=0x80&&status<=0xef){
                running=status;
                const auto kind=status&0xf0u;
                const unsigned n=(kind==0xc0||kind==0xd0)?1:2;
                if(end-pos<n)return false;
                for(unsigned j=0;j<n;++j)if(b[pos++]&128u)return false;
            }else if(status==0xff||status==0xf0||status==0xf7){
                running=0;
                unsigned meta=0;
                if(status==0xff){if(pos>=end)return false;meta=b[pos++];if(meta&128u)return false;}
                std::uint32_t len;
                if(!var(end,len)||len>end-pos)return false;
                if(status==0xff&&meta==0x2f){
                    if(len||pos!=end)return false;
                    eot=true;break;
                }
                if(status==0xff&&meta==0x51){
                    if(len!=3)return false;
                    const auto tempo=(std::uint32_t(b[pos])<<16)|(std::uint32_t(b[pos+1])<<8)|b[pos+2];
                    if(!tempo)return false;
                    if(track==0&&(i.format<=1)){
                        if(tempos.size()>=16384)return false;
                        tempos.push_back({tick,tempo});
                    }else if(i.format==1)outOfTempoTrack=true;
                }
                pos+=len;
            }else return false;
        }
        if(!eot||pos!=end)return false;
        maxTick=std::max(maxTick,tick);
    }
    if(pos!=b.size())return false;
    // Only PPQN format 0/1 with a single tempo track is previewed.
    // Compute the duration with integer arithmetic, retaining fractional ticks
    // until the final conversion. Format 2 and SMPTE remain inspection-only.
    if(i.format<=1&&!smpte&&!outOfTempoTrack){
        std::uint64_t usTicks=0,last=0,tempo=500000;
        for(const auto& t:tempos){
            usTicks+=(t.tick-last)*tempo;last=t.tick;tempo=t.us;
        }
        usTicks+=(maxTick-last)*tempo;
        i.durationMs=usTicks/(1000ull*i.division);
        i.previewable=i.durationMs>0&&i.durationMs<=600000&&b.size()<=2u*1024u*1024u;
    }
    out=i;return true;
}
} // namespace aoe::midi
