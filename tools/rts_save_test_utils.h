#pragma once
#include "rts_save.h"
#include <cassert>

namespace aoe::rts::save::test {
inline void repairChecksum(Bytes& bytes){
    const auto h=checksum(bytes,bytes.size()-4);
    for(unsigned i=0;i<4;++i)bytes[bytes.size()-4+i]=std::uint8_t(h>>(8*i));
}
inline std::size_t waypointTailBytes(const Snapshot& snapshot){
    std::size_t bytes=4*snapshot.match.units.size();
    for(const auto& u:snapshot.match.units)bytes+=12*u.waypoints.size();
    return bytes;
}
inline Bytes v11Fixture(const Snapshot& snapshot){
    auto bytes=encode(snapshot);
    const auto end=bytes.end()-4-snapshot.explored.size();
    bytes.erase(end-waypointTailBytes(snapshot),end);
    bytes[4]=11;repairChecksum(bytes);
    return bytes;
}
// Published v10 has no statistics/speed tail. Older saves lack prior
// measured action totals, so compare against an explicit partial-history state.
inline Bytes v10Fixture(const Snapshot& snapshot){
    auto bytes=v11Fixture(snapshot);
    const auto end=bytes.end()-4-snapshot.explored.size();
    bytes.erase(end-statsTailBytes,end);
    bytes[4]=10;repairChecksum(bytes);
    return bytes;
}
inline Snapshot migrated(Snapshot snapshot){
    snapshot.speed=Speed::Normal;
    snapshot.match.statsSince=snapshot.match.elapsed+1;
    for(auto& t:snapshot.match.teams)t.stats={};
    return snapshot;
}
// Strip the v7 queue tail, generating a v6 fixture with no pending jobs.
inline Bytes v6Fixture(const Snapshot& snapshot){
    assert(static_cast<unsigned>(snapshot.match.mission)<3);
    auto bytes=v10Fixture(snapshot);
    const auto end=bytes.end()-4-snapshot.explored.size();
    assert(std::all_of(end-researchTailBytes,end,[](auto v){return v==0;}));
    bytes.erase(end-researchTailBytes,end);
    bytes[4]=6;
    repairChecksum(bytes);
    return bytes;
}
// Strip the per-unit v6 stance tail to generate a v5 fixture with
// the same simulation and UI selection state.
inline Bytes v5Fixture(const Snapshot& snapshot){
    auto bytes=v6Fixture(snapshot);
    const auto end=bytes.end()-4-snapshot.explored.size();
    bytes.erase(end-4*snapshot.match.units.size(),end);
    bytes[4]=5;
    repairChecksum(bytes);
    return bytes;
}
// Versions 1-4 share the pre-v5 body (subject to their original header and
// patrol differences). Strip the new empty control-state extension to create
// a synthetic v4 fixture; check every removed byte rather than guess offsets.
inline Bytes v4Fixture(Snapshot snapshot){
    snapshot.squads.clear();
    snapshot.formation=Formation::Compact;
    snapshot.selection.clear();
    snapshot.selectedBuilding=0;
    auto bytes=v5Fixture(snapshot);
    constexpr auto extension=4*(1+ControlGroups::count+1+1);
    const auto end=bytes.end()-4-snapshot.explored.size();
    const auto start=end-extension;
    assert(std::all_of(start,end,[](auto v){return v==0;}));
    bytes.erase(start,end);
    bytes[4]=4;
    repairChecksum(bytes);
    return bytes;
}
}
