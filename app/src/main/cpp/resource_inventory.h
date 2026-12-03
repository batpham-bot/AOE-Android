#pragma once
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <vector>

namespace aoe::inventory {

using Bytes = std::vector<std::uint8_t>;
struct Count { std::size_t seen=0, valid=0; };
struct DrsInfo { std::size_t entries=0, slp=0, wav=0; };
struct CampaignMember { std::uint32_t size=0, offset=0; };
struct CampaignInfo {
    std::vector<CampaignMember> members;
    std::size_t classicHeaders=0;
};
struct WaveInfo {
    std::uint32_t sampleRate=0, dataBytes=0;
    std::uint16_t channels=0, bits=0, blockAlign=0;
};

// Structural checks only. No asset is extracted, rewritten, or executed.
bool inspectDrs(const Bytes& bytes, DrsInfo& out);
bool inspectCampaign(const Bytes& bytes, CampaignInfo& out);
bool inspectWave(const Bytes& bytes, WaveInfo& out);
bool inspectMidi(const Bytes& bytes);
bool readPreviewWav(const std::filesystem::path& path, Bytes& bytes);
bool classicScenarioHeader(const std::uint8_t* bytes,std::size_t size);
bool classicDat(const Bytes& compressed);
bool scriptText(const Bytes& bytes);

// Map references are read-only; a nonzero offset points into a validated campaign.
struct ScenarioEntry {
    std::filesystem::path path;
    unsigned width=0,height=0;
    std::uint32_t offset=0,size=0;
    unsigned member=0; // one-based campaign directory index, zero for standalone
};
bool readScenario(const ScenarioEntry& entry, Bytes& bytes);

struct Inventory {
    Count dat,drs,campaign,scenario,wav,midi,ai,per;
    std::size_t drsEntries=0,slpEntries=0,drsWaveEntries=0;
    std::size_t campaignMembers=0,campaignClassicHeaders=0;
    std::size_t standaloneMaps=0,campaignMaps=0,mapsWithObjects=0;
    bool mapsLimited=false;
    std::vector<ScenarioEntry> maps;
    std::size_t otherAudio=0,readErrors=0;
    bool incomplete=false;
    // Only bounded PCM WAV inputs suitable for an explicit preview action.
    std::vector<std::filesystem::path> previewWavs;
};
Inventory scan(const std::filesystem::path& root);

} // namespace aoe::inventory
