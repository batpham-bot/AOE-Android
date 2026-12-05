#pragma once
#include <cstdint>
#include <cstring>
#include <cmath>
#include <array>
#include <utility>
#include <vector>
#include <zlib.h>

namespace aoe::scenario {
struct Object {
    float x,y,z,rotation;
    uint32_t spawnId;
    int16_t type,frame;
    uint8_t owner,state;
};
struct Map {
    uint32_t width=0,height=0;
    bool objectsValid=false;
    std::vector<uint8_t> tiles;
    std::vector<Object> objects;
    std::array<std::array<float,4>,8> resources{};
};
inline uint32_t u32(const uint8_t* p) {
    return uint32_t(p[0]) | uint32_t(p[1])<<8 | uint32_t(p[2])<<16 | uint32_t(p[3])<<24;
}
inline float f32(const uint8_t* p){uint32_t bits=u32(p);float v;std::memcpy(&v,&bits,4);return v;}
inline int16_t i16(const uint8_t* p){return static_cast<int16_t>(uint16_t(p[0])|uint16_t(p[1])<<8);}
inline bool readObjects(const std::vector<uint8_t>& data,size_t n,size_t p,Map& map){
    if(p+132>n||u32(data.data()+p)!=9)return false;
    for(unsigned i=0;i<8;++i)for(unsigned j=0;j<4;++j){
        float v=f32(data.data()+p+4+i*16+j*4);
        if(!std::isfinite(v))return false;
        map.resources[i][j]=v;
    }
    p+=132;
    for(unsigned owner=0;owner<9;++owner){
        if(p+4>n)return false;
        unsigned count=u32(data.data()+p);p+=4;
        if(count>100000||count>(n-p)/23)return false;
        for(unsigned i=0;i<count;++i,p+=23){
            const auto* q=data.data()+p;
            Object o{f32(q),f32(q+4),f32(q+8),f32(q+19),u32(q+12),i16(q+16),0,uint8_t(owner),q[18]};
            if(!std::isfinite(o.x)||!std::isfinite(o.y)||!std::isfinite(o.z)||!std::isfinite(o.rotation))return false;
            map.objects.push_back(o);
        }
    }
    return p+4<=n&&u32(data.data()+p)==9;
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
        candidate.objectsValid=readObjects(data,n,end,candidate);
        if(!candidate.objectsValid){candidate.objects.clear();candidate.resources={};}
    }
    if(matches!=1)return false;
    out=std::move(candidate);
    return true;
}
}
