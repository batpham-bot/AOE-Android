#include "resource_inventory.h"
#include "classic_scenario.h"
#include <cassert>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <zlib.h>

using namespace aoe::inventory;
void put32(Bytes& b,size_t p,uint32_t n){for(unsigned i=0;i<4;++i)b.at(p+i)=uint8_t(n>>(8*i));}
void put16(Bytes& b,size_t p,uint16_t n){b.at(p)=uint8_t(n);b.at(p+1)=uint8_t(n>>8);}
void tag(Bytes& b,size_t p,const char* name){assert(p+4<=b.size());std::memcpy(b.data()+p,name,4);}
Bytes deflateRaw(const Bytes& input){
    Bytes out(compressBound(input.size()));z_stream z{};
    assert(deflateInit2(&z,Z_DEFAULT_COMPRESSION,Z_DEFLATED,-15,8,Z_DEFAULT_STRATEGY)==Z_OK);
    z.next_in=const_cast<Bytef*>(input.data());z.avail_in=static_cast<uInt>(input.size());
    z.next_out=out.data();z.avail_out=static_cast<uInt>(out.size());
    assert(deflate(&z,Z_FINISH)==Z_STREAM_END);out.resize(z.total_out);deflateEnd(&z);return out;
}
Bytes scenario(){
    constexpr size_t p=14272,after=p+12+3*4;
    Bytes body(after+132+9*4+4);
    for(size_t q:{size_t(0),p-14012,p-1424,p})put32(body,q,0xffffff9d);
    put32(body,p+4,2);put32(body,p+8,2);put32(body,after,9);
    put32(body,after+132+9*4,9);
    auto compressed=deflateRaw(body);
    Bytes b(28);tag(b,0,"1.11");put32(b,4,20);
    b.insert(b.end(),compressed.begin(),compressed.end());return b;
}
Bytes campaign(const Bytes& member){
    Bytes b(264+2*520);tag(b,0,"1.00");put32(b,260,2);
    put32(b,264,member.size());put32(b,268,b.size());
    put32(b,784,member.size());put32(b,788,b.size()+member.size());
    b.insert(b.end(),member.begin(),member.end());b.insert(b.end(),member.begin(),member.end());return b;
}
Bytes drs(){
    Bytes b(89);tag(b,40,"1.00");put32(b,56,1);put32(b,60,88);
    tag(b,64," pls");put32(b,68,76);put32(b,72,1);
    put32(b,76,42);put32(b,80,88);put32(b,84,1);return b;
}
Bytes wav(){
    Bytes b(48);tag(b,0,"RIFF");put32(b,4,40);tag(b,8,"WAVE");tag(b,12,"fmt ");
    put32(b,16,16);put16(b,20,1);put16(b,22,1);put32(b,24,22050);put32(b,28,22050);
    put16(b,32,1);put16(b,34,8);tag(b,36,"data");put32(b,40,4);return b;
}
Bytes midi(){return {'M','T','h','d',0,0,0,6,0,0,0,1,0,96,'M','T','r','k',0,0,0,4,0,0xff,0x2f,0};}
void write(const std::filesystem::path& p,const Bytes& b){
    std::ofstream f(p,std::ios::binary);f.write(reinterpret_cast<const char*>(b.data()),b.size());assert(f.good());
}
int main(int argc,char** argv){
    assert(argc==2);
    const std::filesystem::path root=argv[1];
    assert(std::filesystem::is_directory(root)&&std::filesystem::is_empty(root));
    auto s=scenario();aoe::scenario::Map map;
    assert(aoe::scenario::decode(s,map)&&map.width==2&&map.height==2&&map.objectsValid);
    auto c=campaign(s);CampaignInfo ci;
    assert(inspectCampaign(c,ci)&&ci.members.size()==2&&ci.classicHeaders==2);
    auto bad=c;put32(bad,788,ci.members[0].offset);assert(!inspectCampaign(bad,ci));
    bad=c;put32(bad,268,0xffffffff);assert(!inspectCampaign(bad,ci));
    bad=c;put32(bad,260,0xffffffff);assert(!inspectCampaign(bad,ci));
    bad=c;bad.pop_back();assert(!inspectCampaign(bad,ci));
    auto d=drs();DrsInfo di;assert(inspectDrs(d,di)&&di.entries==1&&di.slp==1);
    bad=d;put32(bad,80,0);assert(!inspectDrs(bad,di));
    bad=d;put32(bad,68,0);assert(!inspectDrs(bad,di));
    bad=d;put32(bad,84,0xffffffff);assert(!inspectDrs(bad,di));
    auto w=wav();WaveInfo wi;assert(inspectWave(w,wi)&&wi.dataBytes==4);
    bad=w;put32(bad,40,0xffffffff);assert(!inspectWave(bad,wi));
    bad=w;put16(bad,20,2);assert(!inspectWave(bad,wi));
    bad=w;put16(bad,32,0);assert(!inspectWave(bad,wi));
    bad=w;bad.pop_back();assert(!inspectWave(bad,wi));
    auto m=midi();assert(inspectMidi(m));
    bad=m;bad[11]=2;assert(!inspectMidi(bad));
    bad=m;bad.pop_back();assert(!inspectMidi(bad));
    Bytes dat{'V','E','R',' ','3','.','7',0,0,0,0,0};dat=deflateRaw(dat);
    assert(classicDat(dat));bad=dat;bad.pop_back();assert(!classicDat(bad));
    bad=dat;bad.push_back(0);assert(!classicDat(bad));
    assert(scriptText({'x',10,13,9}));assert(!scriptText({'x',0}));assert(!scriptText({10,13,9}));
    write(root/"fixture.SCN",s);write(root/"fixture.CPX",c);write(root/"fixture.DRS",d);
    write(root/"fixture.WAV",w);write(root/"fixture.MID",m);write(root/"fixture.DAT",dat);
    write(root/"fixture.AI",{'x',10});write(root/"fixture.PER",{'x',0});
    write(root/"broken.SCN",{'1','.'});write(root/"broken.WAV",{'R'});
    auto i=scan(root);
    assert(i.scenario.seen==2&&i.scenario.valid==1&&i.standaloneMaps==1);
    assert(i.campaign.valid==1&&i.campaignMembers==2&&i.campaignMaps==2&&i.mapsWithObjects==3);
    assert(i.maps.size()==3&&i.maps[0].member==0&&i.maps[1].member==1&&i.maps[2].member==2);
    assert(i.drs.valid==1&&i.slpEntries==1&&i.wav.seen==2&&i.wav.valid==1&&i.previewWavs.size()==1);
    assert(i.dat.valid==1&&i.midi.valid==1&&i.ai.valid==1&&i.per.valid==0&&i.per.seen==1);
    assert(!i.incomplete&&!i.mapsLimited&&!i.readErrors);
    for(const auto& entry:i.maps){Bytes raw;assert(readScenario(entry,raw)&&raw==s);}
    Bytes raw;assert(readPreviewWav(i.previewWavs[0],raw)&&raw==w);
    auto changed=i.maps[2];changed.offset=0xffffffff;assert(!readScenario(changed,raw));
    write(root/"fixture.WAV",{'R'});assert(!readPreviewWav(i.previewWavs[0],raw));
    std::cout<<"Resource inventory: valid and malformed inputs, 3 map references, and changed WAV checks passed\n";
}
