#pragma once
#include <cstdint>
#include <vector>
#include <zlib.h>

namespace aoe::scenario {
struct Map {
    uint32_t width=0,height=0;
    std::vector<uint8_t> tiles;
};
inline uint32_t u32(const uint8_t* p) {
    return uint32_t(p[0]) | uint32_t(p[1])<<8 | uint32_t(p[2])<<16 | uint32_t(p[3])<<24;
}
inline bool decode(const std::vector<uint8_t>& raw, Map& out) {
    constexpr size_t limit=32u*1024u*1024u;
    if(raw.size()<28 || raw.size()>limit || u32(raw.data())!=0x31312e31u)return false;
    size_t offset=8ull+u32(raw.data()+4);
    if(offset<28 || offset>=raw.size())return false;
    std::vector<uint8_t> data(limit+1);
    z_stream z{};
    z.next_in=const_cast<Bytef*>(raw.data()+offset);
    z.avail_in=static_cast<uInt>(raw.size()-offset);
    z.next_out=data.data();
    z.avail_out=static_cast<uInt>(data.size());
    if(inflateInit2(&z,-15)!=Z_OK)return false;
    int rc=inflate(&z,Z_FINISH);
    size_t n=z.total_out;
    bool ok=rc==Z_STREAM_END && z.avail_in==0 && n<=limit;
    inflateEnd(&z);
    if(!ok)return false;
    constexpr uint32_t marker=0xffffff9du;
    Map candidate;
    unsigned matches=0;
    for(size_t p=14272;p+12<=n;++p){
        if(u32(data.data()+p)!=marker || u32(data.data()+p-1424)!=marker ||
           u32(data.data()+p-14012)!=marker || u32(data.data()+p-14272)!=marker)continue;
        uint32_t w=u32(data.data()+p+4),h=u32(data.data()+p+8);
        if(!w||!h||w>512||h>512)continue;
        size_t end=p+12+3ull*w*h;
        if(end+4>n)continue;
        if(++matches>1)return false;
        candidate.width=w;candidate.height=h;
        candidate.tiles.assign(data.begin()+p+12,data.begin()+end);
    }
    if(matches!=1)return false;
    out=std::move(candidate);
    return true;
}
}
