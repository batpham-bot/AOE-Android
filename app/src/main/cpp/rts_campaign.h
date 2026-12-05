#pragma once
#include "rts_save.h"
#include <string>

namespace aoe::rts::campaign {
// Independent local records: restarting/loading a match cannot undo a clear.
// No unlock gate: every authored mission remains selectable at every level.
inline constexpr std::uint32_t magic=0x4354524f,version=1,maxTicks=1000000000u;
struct Progress {
    std::array<std::array<std::uint32_t,difficultyCount>,campaignMissionCount> records{};
    std::uint32_t best(Mission mission,Difficulty difficulty)const{
        const auto m=static_cast<unsigned>(mission),d=static_cast<unsigned>(difficulty);
        return m<campaignMissionCount&&d<difficultyCount?records[m][d]:0;
    }
    unsigned cleared(Difficulty difficulty)const{
        unsigned n=0;for(unsigned m=0;m<campaignMissionCount;++m)if(best(static_cast<Mission>(m),difficulty))++n;
        return n;
    }
    bool record(const Match& match){
        const auto m=static_cast<unsigned>(match.mission),d=static_cast<unsigned>(match.difficulty);
        if(m>=campaignMissionCount||d>=difficultyCount||match.result!=1||match.outcome()!=1||!match.elapsed||match.elapsed>maxTicks)return false;
        auto& old=records[m][d];
        if(old&&old<=match.elapsed)return false;
        old=static_cast<std::uint32_t>(match.elapsed);return true;
    }
};
inline std::string timeLabel(std::uint64_t ticks){
    const auto seconds=ticks/hz+(ticks%hz!=0);
    const auto remainder=seconds%60;
    return std::to_string(seconds/60)+":"+(remainder<10?"0":"")+std::to_string(remainder);
}
inline std::string status(const Progress& progress,Mission m,Difficulty d){
    const auto best=progress.best(m,d);
    return best?"Tốt nhất "+timeLabel(best):"Chưa đạt";
}
inline save::Bytes encode(const Progress& progress){
    save::Writer w;w.number(magic);w.number(version);w.number(campaignMissionCount);w.number(difficultyCount);
    for(const auto& row:progress.records)for(auto ticks:row)w.number(ticks);
    w.number(save::checksum(w.bytes,w.bytes.size()));return w.bytes;
}
inline constexpr std::size_t maxBytes=20+4*campaignMissionCount*difficultyCount;
inline bool decode(const save::Bytes& bytes,Progress& out){
    if(bytes.size()<20||bytes.size()>maxBytes)return false;
    save::Reader tail{bytes,bytes.size(),bytes.size()-4};
    if(tail.number()!=save::checksum(bytes,bytes.size()-4))return false;
    save::Reader r{bytes,bytes.size()-4};
    if(r.number()!=magic||r.number()!=version)return false;
    const auto missions=r.count(campaignMissionCount),levels=r.count(difficultyCount);
    if(!r.ok||!missions||levels!=difficultyCount)return false;
    Progress progress;
    for(unsigned m=0;m<missions;++m)for(unsigned d=0;d<levels;++d)progress.records[m][d]=r.count(maxTicks);
    if(!r.ok||r.pos!=r.end)return false;
    out=progress;return true;
}
inline bool read(const std::filesystem::path& path,Progress& out){
    if(path.empty())return false;
    std::ifstream in(path,std::ios::binary|std::ios::ate);
    if(!in)return false;
    const auto n=in.tellg();if(n<=0||n>static_cast<std::streamoff>(maxBytes))return false;
    save::Bytes bytes(static_cast<std::size_t>(n));in.seekg(0);
    return in.read(reinterpret_cast<char*>(bytes.data()),n)&&decode(bytes,out);
}
inline bool write(const std::filesystem::path& path,const Progress& progress){
    if(path.empty())return false;
    const auto bytes=encode(progress);Progress checked;
    if(!decode(bytes,checked))return false;
    auto temp=path;temp+=".tmp";
    {
        std::ofstream out(temp,std::ios::binary|std::ios::trunc);
        if(!out)return false;
        out.write(reinterpret_cast<const char*>(bytes.data()),static_cast<std::streamsize>(bytes.size()));
        out.close();
        if(!out){std::error_code ec;std::filesystem::remove(temp,ec);return false;}
    }
    std::error_code ec;std::filesystem::rename(temp,path,ec);
    if(ec){std::error_code ignored;std::filesystem::remove(temp,ignored);return false;}
    return true;
}
} // namespace aoe::rts::campaign
