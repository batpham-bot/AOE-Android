#pragma once
#include "classic_database.h"
#include "classic_scenario.h"
#include <map>

namespace aoe::classic_map_audit {
struct TypeCount {
    int id=0;std::size_t count=0;
    bool slot=false,recordId=false;
};
struct Coverage {
    std::size_t tiles=0,terrainSlots=0,terrainEnabled=0;
    std::size_t objects=0,slots=0,recordIds=0;
    bool objectsValid=false;
    std::vector<TypeCount> types;
};
inline Coverage compare(const scenario::Map& map,const classic_db::Database& db){
    Coverage c;c.objectsValid=map.objectsValid;
    for(std::size_t p=0;p+2<map.tiles.size();p+=3){
        ++c.tiles;const auto id=map.tiles[p];
        if(id<db.terrains.size()){
            ++c.terrainSlots;if(db.terrains[id].enabled)++c.terrainEnabled;
        }
    }
    if(!map.objectsValid)return c;
    std::map<int,std::size_t> types;
    for(const auto& o:map.objects)++types[o.type];
    for(const auto& kv:types){
        const bool slot=classic_db::knownSlot(db,kv.first),id=classic_db::knownId(db,kv.first);
        c.objects+=kv.second;if(slot)c.slots+=kv.second;if(id)c.recordIds+=kv.second;
        c.types.push_back({kv.first,kv.second,slot,id});
    }
    return c;
}
}
