// Host-side diagnostic exporter. Requires separately built LGPL genieutils.
#include <genie/dat/DatFile.h>
#include <iostream>
#include <exception>
int main(int argc,char** argv){
    if(argc!=3){std::cerr<<"Usage: aoe_unit_export aoe|ror empires.dat\n";return 2;}
    std::string edition=argv[1];
    if(edition!="aoe"&&edition!="ror")return 2;
    try {
        genie::DatFile dat;
        dat.setGameVersion(edition=="aoe"?genie::GV_AoE:genie::GV_RoR);
        dat.load(argv[2]);
        std::cout<<"civ_index,unit_index,unit_id,type,class,hp,standing_graphic,dying_graphic,speed\n";
        for(size_t c=0;c<dat.Civs.size();++c){
            const auto& civ=dat.Civs[c];
            for(size_t i=0;i<civ.Units.size();++i){
                if(i>=civ.UnitPointers.size()||!civ.UnitPointers[i])continue;
                const auto& u=civ.Units[i];
                std::cout<<c<<','<<i<<','<<u.ID<<','<<int(u.Type)<<','<<u.Class<<','<<u.HitPoints<<','<<u.StandingGraphic.first<<','<<u.DyingGraphic<<','<<u.Speed<<'\n';
            }
        }
    }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
