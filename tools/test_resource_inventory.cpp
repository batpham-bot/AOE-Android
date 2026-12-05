#include "resource_inventory.h"
#include "classic_scenario.h"
#include "classic_catalog.h"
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
Bytes mediaDrs(){
    auto wave=wav();
    constexpr size_t slpStart=112,wavStart=176;
    Bytes b(wavStart);tag(b,40,"1.00");put32(b,56,2);put32(b,60,slpStart);
    tag(b,64," pls");put32(b,68,88);put32(b,72,1);
    tag(b,76," vaw");put32(b,80,100);put32(b,84,1);
    put32(b,88,42);put32(b,92,slpStart);put32(b,96,64);
    put32(b,100,71);put32(b,104,wavStart);put32(b,108,wave.size());
    tag(b,slpStart,"2.0N");put32(b,slpStart+4,1);
    b.insert(b.end(),wave.begin(),wave.end());return b;
}
Bytes decodedDat(){
    Bytes b(128);
    std::memcpy(b.data(),"VER 3.7",8);
    put16(b,14,1);put16(b,20,1);put32(b,39,71);
    put16(b,45,1);put32(b,47,1);
    put32(b,85,42);put16(b,108,1);put16(b,110,1);
    return b;
}
Bytes midi(){
    // Synthetic timing and channel-status fixture, not a supplied music file.
    return {'M','T','h','d',0,0,0,6,0,0,0,1,0,96,'M','T','r','k',0,0,0,18,
            0,0xff,0x51,3,0x07,0xa1,0x20,0,0x90,60,64,96,60,0,0,0xff,0x2f,0};
}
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
    assert(di.media.size()==1&&!di.media[0].headerValid);
    auto media=mediaDrs();
    assert(inspectDrs(media,di)&&di.entries==2&&di.slp==1&&di.wav==1&&di.media.size()==2);
    assert(di.media[0].headerValid&&di.media[1].headerValid);
    bad=media;put32(bad,108,0xffffffff);assert(!inspectDrs(bad,di));
    bad=media;bad[176]='X';assert(inspectDrs(bad,di)&&!di.media[1].headerValid);
    bad=d;put32(bad,80,0);assert(!inspectDrs(bad,di));
    bad=d;put32(bad,68,0);assert(!inspectDrs(bad,di));
    bad=d;put32(bad,84,0xffffffff);assert(!inspectDrs(bad,di));
    // Synthetic frame metadata, without copying any original pixel data.
    Bytes slp(73);tag(slp,0,"2.0N");put32(slp,4,1);
    put32(slp,32,64);put32(slp,36,68);put32(slp,48,1);put32(slp,52,1);
    put32(slp,64,72);slp[72]=0x0f;
    std::size_t budget=1;
    assert(inspectSlpTables(slp.data(),slp.size(),budget)==FrameTables::Valid&&budget==0);
    assert(inspectSlpTables(slp.data(),slp.size(),budget)==FrameTables::Limited);
    bad=slp;put32(bad,64,73);budget=1;assert(inspectSlpTables(bad.data(),bad.size(),budget)==FrameTables::Invalid);
    bad=slp;put16(bad,68,2);budget=1;assert(inspectSlpTables(bad.data(),bad.size(),budget)==FrameTables::Invalid);
    bad=slp;put16(bad,68,0x8000);put32(bad,64,0xffffffff);budget=1;
    assert(inspectSlpTables(bad.data(),bad.size(),budget)==FrameTables::Valid);
    bad=slp;put32(bad,52,0xffffffff);budget=1;assert(inspectSlpTables(bad.data(),bad.size(),budget)==FrameTables::Invalid);
    assert(inspectSlpTables(nullptr,73,budget)==FrameTables::Invalid);
    auto w=wav();WaveInfo wi;assert(inspectWave(w,wi)&&wi.dataBytes==4);
    bad=w;put32(bad,40,0xffffffff);assert(!inspectWave(bad,wi));
    bad=w;put16(bad,20,2);assert(!inspectWave(bad,wi));
    bad=w;put16(bad,32,0);assert(!inspectWave(bad,wi));
    bad=w;bad.pop_back();assert(!inspectWave(bad,wi));
    auto m=midi();assert(inspectMidi(m));
    aoe::midi::Info mi;
    assert(aoe::midi::inspect(m,mi)&&mi.events==4&&mi.durationMs==500&&mi.previewable);
    bad=m;bad[11]=2;assert(!inspectMidi(bad));
    bad=m;bad.pop_back();assert(!inspectMidi(bad));
    // A valid chunk table alone does not prove the event stream is readable.
    bad=m;bad[31]=0x81;assert(inspectMidi(bad)&&!aoe::midi::inspect(bad,mi));
    bad=m;bad[25]=4;assert(!aoe::midi::inspect(bad,mi)); // tempo length
    bad=m;bad[38]=0x01;assert(!aoe::midi::inspect(bad,mi)); // missing end-of-track
    bad=m;bad[22]=0x80;bad[23]=0x80;bad[24]=0x80;bad[25]=0x80;assert(!aoe::midi::inspect(bad,mi));
    bad=m;bad[9]=2;assert(aoe::midi::inspect(bad,mi)&&!mi.previewable); // independent sequences
    ScriptEntry script;
    assert(inspectScript({'a',13,10,13,10,'b','c'},script)&&script.lines==3&&script.nonblank==2&&script.longestLine==2);
    assert(!inspectScript({'a',0},script));
    auto decoded=decodedDat();aoe::catalog::Catalog catalog;
    assert(aoe::catalog::parse(decoded,catalog)&&catalog.sounds==1&&catalog.waveRefs.size()==1&&catalog.waveRefs[0]==71);
    assert(catalog.graphics.size()==1&&catalog.graphics[0].slp==42);
    bad=decoded;bad.pop_back();assert(!aoe::catalog::parse(bad,catalog)&&catalog.graphics.empty());
    bad=decoded;put16(bad,20,65535);assert(!aoe::catalog::parse(bad,catalog));
    auto dat=deflateRaw(decoded);Bytes restored;
    assert(aoe::catalog::inflateClassic(dat,restored)&&restored==decoded);
    assert(classicDat(dat));bad=dat;bad.pop_back();assert(!classicDat(bad));
    bad=dat;bad.push_back(0);assert(!classicDat(bad));
    assert(scriptText({'x',10,13,9}));assert(!scriptText({'x',0}));assert(!scriptText({10,13,9}));
    write(root/"fixture.SCN",s);write(root/"fixture.CPX",c);write(root/"fixture.DRS",d);
    write(root/"fixture.WAV",w);write(root/"fixture.MID",m);write(root/"auxiliary.DAT",{'x'});
    for(const char* folder:{"data","data2","unrelated"}) {
        std::filesystem::create_directory(root/folder);
        write(root/folder/"Empires.DAT",dat);
    }
    write(root/"data"/"media.DRS",media);
    write(root/"fixture.AI",{'x',10});write(root/"fixture.PER",{'x',0});
    write(root/"broken.SCN",{'1','.'});write(root/"broken.WAV",{'R'});
    auto i=scan(root);
    assert(i.scenario.seen==2&&i.scenario.valid==1&&i.standaloneMaps==1);
    assert(i.campaign.valid==1&&i.campaignMembers==2&&i.campaignMaps==2&&i.mapsWithObjects==3);
    assert(i.maps.size()==3&&i.maps[0].member==0&&i.maps[1].member==1&&i.maps[2].member==2);
    for(const auto& entry:i.maps)assert(entry.objectsValid&&entry.objects==0);
    assert(i.drs.valid==2&&i.slpEntries==2&&i.drsSlpHeaders==1&&i.drsPcmWaves==1);
    assert(i.slpTablesValid==0&&i.slpTablesInvalid==1&&i.slpTablesLimited==0);
    assert(i.wav.seen==2&&i.wav.valid==1&&i.previewWavs.size()==2&&i.standaloneWavs==1&&i.archiveWavs==1);
    assert(i.datCatalog.seen==3&&i.datCatalog.valid==3&&i.auxiliaryDat==1&&i.databases.size()==3);
    assert(i.datDeep.seen==3&&i.datDeep.valid==0);
    for(const auto& d:i.databases)assert(!d.database&&d.databaseReport.section==aoe::classic_db::Section::Terrain);
    for(size_t j=0;j<3;++j){
        const auto& row=i.databases[j];assert(row.graphicRefs==1&&row.waveRefs==1);
        assert(row.graphicLinked==(j<2?1:0)&&row.waveLinked==(j<2?1:0));
        assert(row.references.size()==2&&row.graphicMultiple==0&&row.waveMultiple==0);
        assert(row.references[0].kind==MediaKind::Slp&&row.references[0].id==42&&row.references[0].copies==(j<2?1u:0u));
        assert(row.references[1].kind==MediaKind::Wav&&row.references[1].id==71&&row.references[1].copies==(j<2?1u:0u));
    }
    assert(i.dat.valid==3&&i.midi.valid==1&&i.midiEvents.valid==1&&i.previewMidi.size()==1);
    assert(i.ai.valid==1&&i.per.valid==0&&i.per.seen==1&&i.scripts.size()==1);
    assert(i.scripts[0].lines==1&&i.scripts[0].bytes==2&&!i.scripts[0].per);
    assert(!i.incomplete&&!i.mapsLimited&&!i.readErrors);
    auto file=[&](const Inventory& inv,const char* name)->const FileCheck&{
        auto it=std::find_if(inv.files.begin(),inv.files.end(),[&](const auto& e){return e.path==name;});
        assert(it!=inv.files.end());return *it;
    };
    assert(i.files.size()==14&&i.filesNeedingAttention==9);
    assert(file(i,"fixture.SCN").state==FileState::Checked&&file(i,"fixture.SCN").detail==Detail::Objects);
    assert(file(i,"fixture.CPX").checked==2&&file(i,"fixture.CPX").total==2);
    assert(file(i,"fixture.DRS").state==FileState::Partial&&file(i,"fixture.DRS").checked==0);
    assert(file(i,"data/media.DRS").state==FileState::Partial&&file(i,"data/media.DRS").slpTablesInvalid==1);
    assert(file(i,"auxiliary.DAT").state==FileState::Auxiliary);
    assert(file(i,"broken.SCN").state==FileState::Unsupported&&file(i,"fixture.PER").state==FileState::Unsupported);
    for(const auto& entry:i.maps){Bytes raw;assert(readScenario(entry,raw)&&raw==s);}
    Bytes raw;assert(readPreviewWav(i.previewWavs[0],raw)&&raw==w);
    assert(readPreviewWav(i.previewWavs[1],raw)&&raw==w);
    auto badAudio=i.previewWavs[1];++badAudio.id;assert(!readPreviewWav(badAudio,raw));
    assert(readMidiPreview(i.previewMidi[0],raw)&&raw==m);
    write(root/"fixture.MID",{'R'});assert(!readMidiPreview(i.previewMidi[0],raw));
    auto changed=i.maps[2];changed.offset=0xffffffff;assert(!readScenario(changed,raw)&&raw.empty());
    changed=i.maps[2];changed.member=1;assert(!readScenario(changed,raw)&&raw.empty());
    changed=i.maps[2];changed.member=3;assert(!readScenario(changed,raw)&&raw.empty());
    bad=c;put32(bad,268,0xffffffff);write(root/"fixture.CPX",bad);
    assert(!readScenario(i.maps[1],raw)&&raw.empty());write(root/"fixture.CPX",c);
    write(root/"fixture.SCN",{'x'});assert(!readScenario(i.maps[0],raw)&&raw.empty());write(root/"fixture.SCN",s);
    // New per-file audit differentiates absent, partially supported and
    // oversized reads, and counts matching IDs rather than choosing one.
    write(root/"data2"/"expansion.DRS",media);
    write(root/"data"/"duplicate.DRS",media);
    auto damaged=media;damaged[176]='X';
    write(root/"data2"/"damaged.DRS",damaged);
    write(root/"unread.WAV",{});
    write(root/"unhandled.ogg",{'x'});
    std::ofstream huge(root/"huge.PER",std::ios::binary);
    huge.seekp(1024*1024);huge.put('x');huge.close();
    auto partialDat=deflateRaw(Bytes(decoded.begin(),decoded.begin()+12));
    std::filesystem::create_directory(root/"bad-data");
    write(root/"bad-data"/"empires.dat",partialDat);
    auto audit=scan(root);
    assert(audit.incomplete&&file(audit,"huge.PER").state==FileState::TooLarge);
    assert(file(audit,"unread.WAV").bytes==0&&file(audit,"unread.WAV").state==FileState::Unsupported);
    assert(file(audit,"unhandled.ogg").state==FileState::Auxiliary&&audit.otherAudio==1);
    assert(file(audit,"bad-data/empires.dat").state==FileState::Partial&&file(audit,"bad-data/empires.dat").checked==0);
    const auto& base=audit.databases[0];const auto& exp=audit.databases[1];const auto& unrelated=audit.databases[2];
    assert(base.graphicMultiple==1&&base.waveMultiple==1&&base.references[0].copies==2&&base.references[1].copies==2&&base.references[1].invalidCopies==0);
    assert(exp.graphicMultiple==1&&exp.waveMultiple==1&&exp.references[0].copies==4&&exp.references[1].copies==3&&exp.references[1].invalidCopies==1);
    assert(unrelated.graphicLinked==0&&unrelated.waveLinked==0&&unrelated.references[0].copies==0);
    assert(scan(root/"missing").incomplete);
    write(root/"fixture.WAV",{'R'});assert(!readPreviewWav(i.previewWavs[0],raw));
    write(root/"data"/"media.DRS",{'R'});assert(!readPreviewWav(i.previewWavs[1],raw));
    std::cout<<"Resource inventory: malformed input, per-file diagnostics, SLP row tables, bounded rereads, isolated links and duplicate references passed\n";
}
