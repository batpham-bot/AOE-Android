#pragma once
#include <cstdint>
#include <cstddef>
#include <utility>
#include <cstring>
#include <string>
#include <vector>
#include <zlib.h>

namespace aoe::catalog {
// Read-only prefix of the classic database. This is not a unit/technology parser.
// Field layout independently checked against the pinned genieutils Sound,
// SoundItem and Graphic serializers and privately supplied files.
using Bytes=std::vector<std::uint8_t>;
struct Graphic {
    unsigned index=0;
    int slp=-1;
    unsigned frames=0,angles=0;
    float seconds=0;
    std::string name;
};
struct Catalog {
    unsigned sounds=0;
    std::size_t prefixEnd=0;
    std::vector<int> slpByGraphic;
    std::vector<std::uint32_t> waveRefs;
    std::vector<Graphic> graphics;
};
inline bool inflateClassic(const Bytes& compressed, Bytes& out){
    constexpr std::size_t limit=32u*1024u*1024u;
    out.clear();
    if(compressed.empty()||compressed.size()>limit)return false;
    Bytes decoded(limit+1);
    z_stream stream{};
    stream.next_in=const_cast<Bytef*>(compressed.data());stream.avail_in=static_cast<uInt>(compressed.size());
    stream.next_out=decoded.data();stream.avail_out=static_cast<uInt>(decoded.size());
    if(inflateInit2(&stream,-MAX_WBITS)!=Z_OK)return false;
    const int rc=inflate(&stream,Z_FINISH);
    const auto size=stream.total_out;
    const bool valid=rc==Z_STREAM_END&&stream.avail_in==0&&size>=12&&size<=limit;
    inflateEnd(&stream);
    if(!valid||std::memcmp(decoded.data(),"VER 3.7",8)!=0)return false;
    decoded.resize(size);out.swap(decoded);return true;
}
inline bool parse(const Bytes& d,Catalog& out){
    out={};
    if(d.size()<12||std::memcmp(d.data(),"VER 3.7",8)!=0)return false;
    std::size_t p=8;
    auto skip=[&](std::size_t n){if(p>d.size()||n>d.size()-p)throw 1;auto q=p;p+=n;return q;};
    auto u16=[&](){auto q=skip(2);return unsigned(d[q])|(unsigned(d[q+1])<<8);};
    auto u32=[&](){auto q=skip(4);return std::uint32_t(d[q])|(std::uint32_t(d[q+1])<<8)|(std::uint32_t(d[q+2])<<16)|(std::uint32_t(d[q+3])<<24);};
    auto count=[&](unsigned limit){auto n=u16();if(n>limit)throw 1;return n;};
    Catalog result;
    try{
        const auto restrictions=count(1024),terrains=count(1024);
        skip(4ull*restrictions*(1+terrains));
        skip(36ull*count(1024));
        result.sounds=count(4096);
        std::size_t soundItems=0;
        for(unsigned i=0;i<result.sounds;++i){
            skip(4);const auto items=count(4096);skip(4);
            soundItems+=items;if(soundItems>100000)throw 1;
            for(unsigned j=0;j<items;++j){
                skip(13);const auto id=u32();skip(2);
                if(id<=2147483647u)result.waveRefs.push_back(id);
            }
        }
        const auto graphics=count(16384);
        std::vector<std::uint32_t> pointers;
        pointers.reserve(graphics);
        result.slpByGraphic.resize(graphics,-1);
        for(unsigned i=0;i<graphics;++i)pointers.push_back(u32());
        for(unsigned i=0;i<graphics;++i){
            if(!pointers[i])continue;
            const auto start=skip(34);const auto slp=u32();
            skip(14);
            const auto deltas=count(4096);skip(2);
            const auto flag=skip(1);
            const auto frames=u16(),angles=count(360);
            skip(4);
            auto duration=u32();float seconds=0;
            std::memcpy(&seconds,&duration,4);
            skip(8);skip(16ull*deltas+(d[flag]?12ull*angles:0));
            std::string name(reinterpret_cast<const char*>(d.data()+start),21);
            const auto end=name.find(char(0));if(end!=std::string::npos)name.resize(end);
            if(slp<=2147483647u){result.slpByGraphic[i]=int(slp);result.graphics.push_back({i,int(slp),frames,angles,seconds,std::move(name)});}
        }
    }catch(int){return false;}
    result.prefixEnd=p;out=std::move(result);return true;
}
}
