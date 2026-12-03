#pragma once
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <vector>
#include "midi_inspector.h"
#include "classic_database.h"
#include <optional>

namespace aoe::inventory {

using Bytes = std::vector<std::uint8_t>;
struct Count { std::size_t seen=0, valid=0; };
enum class MediaKind { Slp, Wav };
struct MediaEntry {
    MediaKind kind=MediaKind::Slp;
    std::uint32_t id=0,offset=0,size=0;
    bool headerValid=false;
};
enum class FrameTables { Valid, Invalid, Limited };
// Checks dimensions and row table ranges, not pixel command streams.
FrameTables inspectSlpTables(const std::uint8_t* bytes,std::size_t size,std::size_t& rowBudget);
struct DrsInfo {
    std::size_t entries=0, slp=0, wav=0;
    std::vector<MediaEntry> media;
};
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
struct MidiEntry {
    std::filesystem::path path;
    aoe::midi::Info info;
};
bool readMidiPreview(const MidiEntry& entry,Bytes& bytes);
struct ScriptEntry {
    std::filesystem::path path;
    bool per=false;
    std::size_t bytes=0,lines=0,nonblank=0,longestLine=0;
};
bool inspectScript(const Bytes& bytes,ScriptEntry& entry);
bool readPreviewWav(const std::filesystem::path& path, Bytes& bytes);
struct AudioEntry {
    std::filesystem::path path;
    std::uint32_t id=0,offset=0,size=0; // size == 0 for a standalone file
};
bool readPreviewWav(const AudioEntry& entry,Bytes& bytes);
bool classicScenarioHeader(const std::uint8_t* bytes,std::size_t size);
bool classicDat(const Bytes& compressed);
bool scriptText(const Bytes& bytes);

// Map references are read-only; a nonzero offset points into a validated campaign.
struct ScenarioEntry {
    std::filesystem::path path;
    unsigned width=0,height=0;
    std::uint32_t offset=0,size=0;
    unsigned member=0; // one-based campaign directory index, zero for standalone
    bool objectsValid=false;
    std::size_t objects=0;
};
bool readScenario(const ScenarioEntry& entry, Bytes& bytes);

// Local diagnostics only; no proprietary file contents are retained here.
enum class FileKind { Dat, Drs, Scenario, Campaign, Wave, Midi, Ai, Per, OtherAudio };
enum class FileState { Checked, Partial, Unsupported, Auxiliary, TooLarge, ReadError };
enum class Detail { None, Catalog, Database, Media, Maps, Objects, Preview, Events, Lines };
struct FileCheck {
    std::filesystem::path path; // relative to the scanned root
    FileKind kind=FileKind::Dat;
    FileState state=FileState::Unsupported;
    std::uintmax_t bytes=0;
    Detail detail=Detail::None;
    std::size_t checked=0,total=0;
    std::size_t slpTablesValid=0,slpTablesInvalid=0,slpTablesLimited=0;
};
struct MediaReference {
    MediaKind kind=MediaKind::Slp;
    std::uint32_t id=0;
    std::size_t copies=0; // count of matching checked headers, not load precedence
    std::size_t invalidCopies=0; // matching records whose headers did not pass
};
struct DatSummary {
    std::filesystem::path path;
    std::size_t sounds=0,graphicRefs=0,graphicLinked=0,waveRefs=0,waveLinked=0;
    std::size_t graphicMultiple=0,waveMultiple=0;
    std::vector<MediaReference> references;
    classic_db::Report databaseReport;
    std::optional<classic_db::Database> database;
    std::vector<std::size_t> terrainCopies;
    std::size_t terrainSlpRefs=0,terrainSlpLinked=0;
};
struct Inventory {
    Count dat,datCatalog,datDeep,drs,campaign,scenario,wav,midi,midiEvents,ai,per;
    std::vector<MidiEntry> previewMidi;
    std::vector<ScriptEntry> scripts;
    bool scriptLimited=false,midiLimited=false;
    std::size_t auxiliaryDat=0,drsSlpHeaders=0,drsPcmWaves=0;
    std::size_t slpTablesValid=0,slpTablesInvalid=0,slpTablesLimited=0;
    std::vector<DatSummary> databases;
    std::vector<FileCheck> files;
    std::size_t filesNeedingAttention=0;
    std::size_t drsEntries=0,slpEntries=0,drsWaveEntries=0;
    std::size_t campaignMembers=0,campaignClassicHeaders=0;
    std::size_t standaloneMaps=0,campaignMaps=0,mapsWithObjects=0;
    bool mapsLimited=false;
    std::vector<ScenarioEntry> maps;
    std::size_t otherAudio=0,readErrors=0;
    bool incomplete=false;
    // Only bounded PCM WAV inputs suitable for an explicit preview action.
    std::size_t standaloneWavs=0,archiveWavs=0;
    bool audioLimited=false;
    std::vector<AudioEntry> previewWavs;
};
Inventory scan(const std::filesystem::path& root);

} // namespace aoe::inventory
