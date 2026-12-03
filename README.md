# AOE Android

Native Android engineering prototype for a mobile implementation of Age of Empires (1997) and The Rise of Rome.

## Current status

- SDL2 Android app using native C++17.
- ARM64 APK build; GitHub Actions does not run an Android emulator.
- Native DRS/JASC-PAL/SLP 2.0N resource decoder.
- Android folder picker imports the user's own game archives into app-private storage.
- The renderer attempts to display a sample SLP sprite after import.

This is not yet a playable game. The current map is still a renderer/input prototype; full scenario gameplay, complete terrain and unit definitions, campaign progression, AI execution and gameplay audio integration remain future work.

When compatible scenario files are present, startup now opens the imported map
library. The map library is a read-only diagnostic preview using decoded terrain
and object locations, not scenario gameplay. The FIELD TEST button opens the
separate simulation prototype, with a touch-friendly command panel organized by
orders, economy, building, training and research. The MAP LIBRARY button returns
to the imported map list. The flat terrain renderer rejects frames whose opaque
shape does not match its diamond footprint.

Run the synthetic UI/terrain layout checks on a development host with:
```
g++ -std=c++17 -I app/src/main/cpp tools/test_prototype_layout.cpp -o /tmp/test-prototype-layout
/tmp/test-prototype-layout
```
These checks do not build an Android APK or run an emulator.

The map library also indexes compatible members of classic CPN/CPX containers
without extracting them to separate files. SCN/SCX and CPN/CPX buttons jump
between the standalone and campaign map groups. These are still preview-only
maps; mission objectives, triggers and progression are not implemented.

Open **FILES** in the map library for a background scan of local imported data:
- DAT: bounded raw-DEFLATE validation and classic version header for
  `empires.dat`; other DAT files are counted separately as auxiliary files
  (their formats are not interpreted). The CATALOG page parses sound and
  graphic metadata from each compatible database and counts unique resource
  IDs found in valid SLP headers or PCM WAV entries in local DRS archives.
  It looks in the same directory and, for a data2 database, its sibling data
  directory. Matches are availability checks, not proof of renderer or audio
  behavior, a full unit/technology decoder, or engine loading precedence.
- DRS: validated directory and resource byte ranges, with SLP header and PCM
  WAV checks. SLP header validity is not proof that every frame decodes.
- SCN/SCX and CPN/CPX: header checks and counts of successfully decoded maps
  and object sections; up to 512 previews.
- WAV: PCM chunk validation for both loose files and embedded DRS records.
  The FILES and DRS buttons jump between the two groups. Explicitly select
  PLAY/STOP and PREVIOUS/NEXT to preview a mono/stereo 8/16-bit sample (at
  most 8 MiB and 30 seconds); malformed chunks remain unsupported. Archived
  samples are reread and validated by record ID and byte range before playback,
  without exporting asset files.
- MIDI: bounded standard MIDI file event checks (delta-times, channel data,
  running status, meta/SysEx lengths, end-of-track), plus tempo-based duration
  estimates for format 0/1 PPQN files. Open **MIDI** for PLAY, STOP and file
  selection. Only validated compatible files under 2 MiB or exactly 2 MiB,
  with a duration of up to 10 minutes, are submitted to Android MediaPlayer.
  The file is reread before playback, played only on explicit request in
  the foreground, and stopped when leaving the preview or losing audio focus.
  Player errors and unsupported variants are reported, not silently ignored.
  Android playback support depends on the actual device.
- AI/PER: plausible text and line statistics only. The **SCRIPTS** page
  lists each imported compatible file's kind, byte count, lines, nonblank
  lines and longest line. No script execution or interpretation.

These counts describe structural compatibility, not gameplay readiness.
Unsupported variants and read errors are reported separately from decoded maps.
The scan reads at most 10,000 directory entries and size-limits each file and
inflated DAT/scenario. The reference index is capped at 64 databases and
200,000 media/reference IDs each; the lists are capped at 4,096 WAVs,
512 MIDI previews and 2,048 script metadata records. MIDI validation is
bounded to 500,000 events, 4,096 tracks and 16,384 tempo records per file.
See the [standard MIDI file description](https://midi.org/standard-midi-files)
and [Android supported formats](https://developer.android.com/media/platform/supported-formats).
The DAT prefix layout is checked against the pinned
[genieutils serializers](https://github.com/Tapsa/genieutils/tree/6c4a05ab307dd8137b08618bb8cf00596455f9ef/src/dat).
No game data is written to CI, logs or the APK by the inventory scanner.
MIDI playback uses a temporary copy in app-private cache solely to provide
an open file descriptor to the Android decoder and unlinks it immediately
after initialization (or cleans it up on failure/stop).

The ARM64 APK workflow runs synthetic host parser/layout regression tests
before building. To run the native inventory tests locally:
```
g++ -std=c++17 -Wall -Wextra -Werror -I app/src/main/cpp tools/test_resource_inventory.cpp app/src/main/cpp/resource_inventory.cpp -lz -o /tmp/test-resource-inventory
/tmp/test-resource-inventory "$(mktemp -d)"
```

## Importing game data

Install the ARM64 APK. From an Android file manager, open or share your own compatible data ZIP with the app. The app validates and imports the archive in private storage without opening the in-game data picker. If a valid installed data set already exists, it is reused rather than replaced. You can also use the DATA button to import a ZIP or folder manually.

The downloaded CI ZIP contains the APK and installation instructions, never proprietary game data. See [Vietnamese installation instructions](docs/INSTALL_VI.txt).

## Build

GitHub Actions builds an ARM64 debug APK artifact named aoe-android-arm64-debug-apk. No emulator is booted or tested.

## Legal notice

The repository does not contain Microsoft's proprietary game files. Users must supply game data from a lawful copy. Do not commit copyrighted assets to this repository.
