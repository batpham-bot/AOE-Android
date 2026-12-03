#include "resource_inventory.h"
#include "classic_scenario.h"
#include <algorithm>
#include <array>
#include <cctype>
#include <cstring>
#include <fstream>
#include <string>
#include <zlib.h>

namespace aoe::inventory {
namespace {
constexpr std::size_t MiB=1024*1024;
std::uint32_t le32(const std::uint8_t* p){
    return std::uint32_t(p[0])|(std::uint32_t(p[1])<<8)|(std::uint32_t(p[2])<<16)|(std::uint32_t(p[3])<<24);
}
std::uint16_t le16(const std::uint8_t* p){return std::uint16_t(p[0])|(std::uint16_t(p[1])<<8);}
std::uint32_t be32(const std::uint8_t* p){
    return (std::uint32_t(p[0])<<24)|(std::uint32_t(p[1])<<16)|(std::uint32_t(p[2])<<8)|p[3];
}
std::uint16_t be16(const std::uint8_t* p){return (std::uint16_t(p[0])<<8)|p[1];}
bool tag(const std::uint8_t* p,const char* s){return std::memcmp(p,s,4)==0;}
bool range(std::size_t n,std::uint64_t offset,std::uint64_t len){return offset<=n&&len<=n-offset;}
std::string extension(const std::filesystem::path& p){
    auto s=p.extension().string();
    std::transform(s.begin(),s.end(),s.begin(),[](unsigned char c){return char(std::tolower(c));});
    return s;
}
bool readBounded(const std::filesystem::path& path,std::size_t limit,Bytes& out){
    std::ifstream f(path,std::ios::binary|std::ios::ate);
    if(!f)return false;
    const auto size=f.tellg();
    if(size<=0 || std::uint64_t(size)>limit)return false;
    out.resize(static_cast<std::size_t>(size));
    f.seekg(0);
    return bool(f.read(reinterpret_cast<char*>(out.data()),size));
}
}

bool inspectDrs(const Bytes& b,DrsInfo& out){
    out={};
    if(b.size()<64||!tag(b.data()+40,"1.00"))return false;
    const auto tables=le32(b.data()+56),first=le32(b.data()+60);
    const auto tableEnd=64ull+12ull*tables;
    if(!tables||tables>4096||first>b.size()||tableEnd>first)return false;
    DrsInfo info;
    for(std::uint32_t i=0;i<tables;++i){
        const auto* p=b.data()+64+12*i;
        const auto offset=le32(p+4),count=le32(p+8);
        if(count>10000000-info.entries||offset<tableEnd||!range(first,offset,12ull*count))return false;
        std::string ext(reinterpret_cast<const char*>(p),4);
        ext.erase(std::remove(ext.begin(),ext.end(),' '),ext.end());
        for(std::uint32_t j=0;j<count;++j){
            const auto* entry=b.data()+offset+12ull*j;
            if(le32(entry+4)<first||!range(b.size(),le32(entry+4),le32(entry+8)))return false;
        }
        info.entries+=count;
        if(ext=="slp"||ext=="pls")info.slp+=count;
        if(ext=="wav"||ext=="vaw")info.wav+=count;
    }
    if(!info.entries)return false;
    out=info;return true;
}

bool classicScenarioHeader(const std::uint8_t* b,std::size_t size){
    if(!b||size<28||!tag(b,"1.11"))return false;
    const std::uint64_t start=8ull+le32(b+4);
    return start>=28&&start<size;
}

bool inspectCampaign(const Bytes& b,CampaignInfo& out){
    out={};
    // Classic directory: version, 256-byte title, count, then 520-byte
    // entries with size/offset and two opaque name fields. Only ranges are read.
    if(b.size()<264||!tag(b.data(),"1.00"))return false;
    const auto count=le32(b.data()+260);
    const std::uint64_t tableEnd=264ull+520ull*count;
    if(!count||count>4096||tableEnd>b.size())return false;
    CampaignInfo candidate;
    candidate.members.reserve(count);
    for(std::uint32_t i=0;i<count;++i){
        const auto* p=b.data()+264+520ull*i;
        CampaignMember m{le32(p),le32(p+4)};
        if(!m.size||m.offset<tableEnd||!range(b.size(),m.offset,m.size))return false;
        if(classicScenarioHeader(b.data()+m.offset,m.size))++candidate.classicHeaders;
        candidate.members.push_back(m);
    }
    auto sorted=candidate.members;
    std::sort(sorted.begin(),sorted.end(),[](auto a,auto b){return a.offset<b.offset;});
    for(std::size_t i=1;i<sorted.size();++i)
        if(std::uint64_t(sorted[i-1].offset)+sorted[i-1].size>sorted[i].offset)return false;
    out=std::move(candidate);return true;
}

bool inspectWave(const Bytes& b,WaveInfo& out){
    out={};
    if(b.size()<12||!tag(b.data(),"RIFF")||!tag(b.data()+8,"WAVE"))return false;
    const auto end=8ull+le32(b.data()+4);
    if(end<12||end>b.size())return false;
    WaveInfo candidate;
    bool haveFmt=false,haveData=false;
    for(std::uint64_t pos=12;pos<end;){
        if(!range(end,pos,8))return false;
        const auto* p=b.data()+pos;
        const auto len=le32(p+4);
        const auto next=pos+8ull+len+(len&1u);
        if(next>end)return false;
        if(tag(p,"fmt ")){
            if(haveFmt||len<16||le16(p+8)!=1)return false; // PCM only
            candidate.channels=le16(p+10);candidate.sampleRate=le32(p+12);
            const auto rate=le32(p+16);
            candidate.blockAlign=le16(p+20);candidate.bits=le16(p+22);
            if((candidate.channels!=1&&candidate.channels!=2)||!candidate.sampleRate||candidate.sampleRate>192000||
               (candidate.bits!=8&&candidate.bits!=16&&candidate.bits!=24&&candidate.bits!=32)||
               candidate.blockAlign!=candidate.channels*(candidate.bits/8)||
               rate!=std::uint64_t(candidate.sampleRate)*candidate.blockAlign)return false;
            haveFmt=true;
        }else if(tag(p,"data")){
            if(haveData||!len)return false;
            candidate.dataBytes=len;haveData=true;
        }
        pos=next;
    }
    if(!haveFmt||!haveData||candidate.dataBytes%candidate.blockAlign)return false;
    out=candidate;return true;
}

bool readPreviewWav(const std::filesystem::path& path,Bytes& bytes){
    WaveInfo w;
    return readBounded(path,8*MiB,bytes)&&inspectWave(bytes,w)&&
           (w.bits==8||w.bits==16)&&w.dataBytes<=30ull*w.sampleRate*w.blockAlign;
}

bool inspectMidi(const Bytes& b){
    if(b.size()<14||!tag(b.data(),"MThd"))return false;
    const auto header=be32(b.data()+4);
    if(header<6||!range(b.size(),8,header))return false;
    const auto format=be16(b.data()+8),tracks=be16(b.data()+10),division=be16(b.data()+12);
    if(format>2||!tracks||tracks>4096||(format==0&&tracks!=1)||!division)return false;
    std::uint64_t pos=8ull+header;
    for(unsigned i=0;i<tracks;++i){
        if(!range(b.size(),pos,8)||!tag(b.data()+pos,"MTrk"))return false;
        const auto len=be32(b.data()+pos+4);
        if(!len||!range(b.size(),pos+8,len))return false;
        pos+=8ull+len;
    }
    return pos==b.size();
}

bool classicDat(const Bytes& b){
    if(b.empty()||b.size()>32*MiB)return false;
    z_stream stream{};
    stream.next_in=const_cast<Bytef*>(b.data());stream.avail_in=static_cast<uInt>(b.size());
    if(inflateInit2(&stream,-15)!=Z_OK)return false;
    std::array<std::uint8_t,16384> buffer{};
    std::array<std::uint8_t,8> prefix{};
    std::size_t prefixSize=0;
    int status;
    do{
        stream.next_out=buffer.data();stream.avail_out=static_cast<uInt>(buffer.size());
        status=inflate(&stream,Z_NO_FLUSH);
        const auto produced=buffer.size()-stream.avail_out;
        const auto take=std::min(produced,prefix.size()-prefixSize);
        std::copy_n(buffer.data(),take,prefix.data()+prefixSize);prefixSize+=take;
        if(stream.total_out>32*MiB){status=Z_DATA_ERROR;break;}
    }while(status==Z_OK);
    const bool ok=status==Z_STREAM_END&&stream.avail_in==0&&stream.total_out>=12&&
                  prefixSize==8&&std::memcmp(prefix.data(),"VER 3.7",8)==0;
    inflateEnd(&stream);
    return ok;
}

bool scriptText(const Bytes& b){
    if(b.empty()||b.size()>MiB)return false;
    bool content=false;
    for(auto x:b){
        if(x==0||(x<32&&x!='\t'&&x!='\r'&&x!='\n'&&x!=0x1a))return false;
        if(x>32&&x!=0x7f)content=true;
    }
    return content;
}

bool readScenario(const ScenarioEntry& entry, Bytes& bytes) {
    if(!entry.member)return readBounded(entry.path,32*MiB,bytes);
    if(!entry.offset||!entry.size||entry.size>32*MiB)return false;
    std::ifstream f(entry.path,std::ios::binary|std::ios::ate);
    if(!f)return false;
    const auto length=f.tellg();
    if(length<0||!range(static_cast<std::size_t>(length),entry.offset,entry.size))return false;
    bytes.resize(entry.size);f.seekg(entry.offset);
    return bool(f.read(reinterpret_cast<char*>(bytes.data()),entry.size));
}

Inventory scan(const std::filesystem::path& root){
    Inventory result;
    std::error_code ec;
    std::size_t visited=0;
    auto addMap=[&](const Bytes& raw,const std::filesystem::path& path,unsigned member,
                    std::uint32_t offset,std::uint32_t size){
        if(result.maps.size()>=512){result.mapsLimited=true;return;}
        aoe::scenario::Map map;
        if(!aoe::scenario::decode(raw,map))return;
        result.maps.push_back({path,map.width,map.height,offset,size,member});
        if(member)++result.campaignMaps;else ++result.standaloneMaps;
        if(map.objectsValid)++result.mapsWithObjects;
    };
    for(std::filesystem::recursive_directory_iterator it(root,std::filesystem::directory_options::skip_permission_denied,ec),end;
        it!=end;it.increment(ec)){
        if(ec){result.incomplete=true;ec.clear();continue;}
        if(++visited>10000){result.incomplete=true;break;}
        if(it->is_symlink(ec)||!it->is_regular_file(ec)){if(ec)result.incomplete=true;continue;}
        const auto path=it->path();
        const auto ext=extension(path);
        Count* count=nullptr;
        std::size_t limit=64*MiB;
        if(ext==".dat"){count=&result.dat;limit=32*MiB;}
        else if(ext==".drs")count=&result.drs;
        else if(ext==".cpn"||ext==".cpx")count=&result.campaign;
        else if(ext==".scn"||ext==".scx"){count=&result.scenario;limit=32*MiB;}
        else if(ext==".wav"){count=&result.wav;limit=32*MiB;}
        else if(ext==".mid"||ext==".midi"){count=&result.midi;limit=16*MiB;}
        else if(ext==".ai"){count=&result.ai;limit=MiB;}
        else if(ext==".per"){count=&result.per;limit=MiB;}
        else if(ext==".mp3"||ext==".ogg"){++result.otherAudio;continue;}
        else continue;
        ++count->seen;
        Bytes b;
        if(!readBounded(path,limit,b)){++result.readErrors;continue;}
        bool valid=false;
        if(count==&result.dat)valid=classicDat(b);
        else if(count==&result.drs){
            DrsInfo d;valid=inspectDrs(b,d);
            if(valid){result.drsEntries+=d.entries;result.slpEntries+=d.slp;result.drsWaveEntries+=d.wav;}
        }else if(count==&result.campaign){
            CampaignInfo c;valid=inspectCampaign(b,c);
            if(valid){
                result.campaignMembers+=c.members.size();result.campaignClassicHeaders+=c.classicHeaders;
                for(std::size_t j=0;j<c.members.size();++j){
                    const auto m=c.members[j];
                    if(m.size>32*MiB||!classicScenarioHeader(b.data()+m.offset,m.size))continue;
                    if(result.maps.size()>=512){result.mapsLimited=true;break;}
                    Bytes raw(b.begin()+m.offset,b.begin()+m.offset+m.size);
                    addMap(raw,path,static_cast<unsigned>(j+1),m.offset,m.size);
                }
            }
        }else if(count==&result.scenario){
            valid=classicScenarioHeader(b.data(),b.size());
            if(valid)addMap(b,path,0,0,0);
        }
        else if(count==&result.wav){
            WaveInfo w;valid=inspectWave(b,w);
            if(valid&&b.size()<=8*MiB&&w.dataBytes<=30ull*w.sampleRate*w.blockAlign&&
               (w.bits==8||w.bits==16))result.previewWavs.push_back(path);
        }else if(count==&result.midi)valid=inspectMidi(b);
        else valid=scriptText(b);
        if(valid)++count->valid;
    }
    if(ec)result.incomplete=true;
    std::sort(result.previewWavs.begin(),result.previewWavs.end());
    std::sort(result.maps.begin(),result.maps.end(),[](const auto& a,const auto& b){
        // Standalone maps first, then campaign members in directory order.
        if(bool(a.member)!=bool(b.member))return !a.member;
        return a.path==b.path?a.member<b.member:a.path<b.path;
    });
    return result;
}
} // namespace aoe::inventory
