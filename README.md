# AOE Android

Native Android project with an independent real-time strategy prototype and a
separate **read-only** inspector for compatible local classic game data formats.

## Current status

- Vietnamese is the default in-game language, including the command HUD,
  match dialogs, help pages, local-data inspector and status messages.
  Embedded licensed DejaVu Sans glyph atlases support all 146 Vietnamese
  vowel/letter variants and UTF-8 clipping; no system font or network required.
  The English command
  names below describe mechanics; Vietnamese on-screen equivalents are in
  `docs/INSTALL_VI.txt`. See `app/src/main/assets/licenses/DejaVu.txt`.
  To regenerate the atlases, run `python tools/generate_vietnamese_font.py <path-to-DejaVuSans.ttf>`
  with Pillow installed; normal Android builds use the checked-in atlas.

- SDL2 Android app using native C++17; ARM64 APK build.
- Independent RTS field match with five authored scenarios, a seeded 48 × 32
  skirmish, original isometric vector art and no external data requirement.
- Native DRS/JASC-PAL/SLP 2.0N resource decoder and private local data importer.
- No startup import prompt or blocking data overlay. If the user supplies data,
  the map library opens after loading; **PLAY RTS** returns to the field.

### Independent field match

**MATCH > MISSIONS** offers five original scenarios. Outpost is the original
test skirmish (destroy the opposing core). Supply Crossing has fixed river
crossings; build two complete depots and accumulate 140 supplies. Hold Relay
starts with basic defenses and requires surviving for 150 game seconds against
raiders. Twin Crossings features a 52 × 34 battlefield (1,768 cells) with two
fixed causeways across a river; destroy the opposing core. Signal Network is
a 42 × 28 board with three objective beacons. Keep living friendly combat
units within 2.5 tiles of two beacons without hostile combat units in either
zone for 30 consecutive game seconds. Workers do not claim beacons and
construction cannot occupy their centers. Standard and Veteran AI send a
combat unit to contest occupied beacons; the minimap marks beacon locations
but never reports enemy control outside current vision. The camera, minimap,
fog and pathfinding support all board sizes. Multi-goal routing uses a single
deterministic A* search per set of alternatives, with stable ties for equally
short destinations;
the minimap terrain mesh is cached until visibility or mission changes. In every mission the loss condition is destruction of the player's
core; destroying the opposing core also wins. Win and choose NEXT MISSION to
advance to the following scenario. All scenarios are also freely selectable
with confirmation; switching mission never alters the manual save slot.
A separate app-private campaign record keeps the quickest successful clear
per mission and difficulty, including across relaunches. Every mission remains
selectable regardless of previous results. An unreadable campaign file is
preserved rather than overwritten.
Choose the difficulty before choosing a mission. RELAXED delays enemy raids
by 70 game seconds and commits at most two attackers at a time; STANDARD
retains the previous AI. VETERAN starts raids earlier, prioritizes nearby
threats, repairs damaged priority structures, builds depots and advanced
structures, reserves resources for research, and trains higher-tier units.
All difficulties use the same starting units, stocks, prices and rules.
Difficulty carries over to the next mission and is stored in both save slots.
The five campaign maps and objectives are hand-authored. Choose **Đấu tùy chọn**
under **Trận đấu > Nhiệm vụ** to face the AI on a generated 48 × 32 map.
Tap the three digits to choose a code from 000 to 999. Each code selects a
reproducible layout with mirrored ponds, two river crossings, matched starting
resources and supplies farther from each base. Difficulty changes the AI's
behavior. Restart reuses the same map code. The win condition is destroying
the opposing core. Campaign best times track the five authored missions.
Skirmish saves use v13 and store the map code, units, buildings, fog and orders.
Campaign matches without a resource rally continue to write v12.
A resource rally is saved in v14. Matches without one retain the earlier save
layout (campaign v12 or skirmish v13).


Select a crew member and tap a resource to collect material. Workers deliver
limited cargo to a reachable depot or core before adding it to the stockpile.
Workers with exhausted or unreachable targets try a reachable same-kind
resource within their own five-tile sight radius. They preserve cargo and
the intended work after delivery; hidden distant sources and enemy gardens
are not automatically selected. Select cargo-carrying workers and tap a
completed friendly core/depot to explicitly use that drop-off, even if it
is damaged. Existing gathering resumes afterward; unrelated work is not
automatically started. A lost or statically blocked depot falls back to
another reachable drop-off. Cargo is retained if none is reachable.
Mệnh lệnh > Trả hàng still selects a reachable depot automatically.
Choose a building in ECONOMY or BUILD, select a site and confirm it;
workers must reach it and finish it. Select a worker and tap a friendly
unfinished or damaged structure to build or repair it. TRAIN reserves
population and pays resources, then queues the job at an appropriate building.
Cost strips also show the real command prerequisites: remaining queue space,
missing producer, population reservation, tier limit or insufficient stock.
Tapping a restricted action explains why, without charging resources.
TRAIN > PRODUCERS pauses time to list owned production buildings (including
unfinished sites), all three queue slots with active progress, estimated waiting time and
specific completed-job blocks (population limit or no free spawn).
Tap a building name to select it, center the camera and return to training.
Tap an occupied queue slot instead to manage that job: cancel refunds its
paid cost and population reservation; canceling the active job resets
progress for the next job. Lên kế tiếp moves a waiting third-slot job
ahead of the second slot, without interrupting current production.
Automatic producer choice prefers non-stalled exits, then least remaining
training work, with stable ID ties; explicit producer selection is honored.
CREW is available
in both TRAIN and ECONOMY. CLOSE returns without changing selection.
Units wait for a free spawn cell. RESEARCH unlocks later-tier buildings and
improves combat or collection. ORDERS selects groups, stops units, returns
cargo, or enables ATTACK MOVE (engage enemies in range and resume the route).
PATROL repeats between each combat unit's starting tile and a destination
(nearby distinct positions for groups). Units engage targets in range without
abandoning the patrol. STOP or a new order cancels it; blocked routes wait and
retry. Selected patrols mark both explored endpoints. Crew cannot patrol.
Enable **Mệnh lệnh > Xếp điểm** and tap destinations in order, or hold Shift
while clicking the battlefield with a mouse. An idle unit starts immediately.
Units already moving can store eight additional destinations each. Select
**Vừa đi vừa đánh** before adding a combat leg. Groups use their selected
formation for each new destination. A replacement order or **Dừng** clears
the queue. An impassable destination is skipped when its turn comes.
Selected units show their queued destinations on explored ground.
Tap a friendly producer and choose **Huấn luyện > Tập kết**. A ground
destination sends new units to nearby free cells. From a core, tap a visible
resource instead to give new workers a gather order. They prefer the free
exit with the shortest route to the source. If the source is exhausted or
unreachable, they try the same material within sight and otherwise stay idle.
**Bỏ tập kết** clears the flag for future trainees. **Hủy lệnh cuối** refunds
the last queued job. Tap a hostile target with
combat units selected to attack. Direct attacks share the same team sight as
the battlefield. When the target disappears into fog, the unit approaches its
last seen tile until it can scout that tile or see the target again. Selected
units mark the last seen tile on explored terrain. Save v16 keeps this state.
Destroy the opposing core to win. The
opponent collects resources and builds and trains using the same rules.
Drag to pan and pinch to zoom around the point between your fingers. Tap or
drag the minimap to move the camera; its outlined area shows the current view.
To build, select a crew and building type, tap the proposed site, and confirm
in the placement panel. A green outline means the visible site passes the
initial occupancy, stock and tier checks; a red outline shows a rejection.
The confirmation checks the actual route and charges only on success. CANCEL
leaves resources and worker orders unchanged. Box selection only starts in
the unobstructed battlefield; dragging across controls does not issue orders.
In ECONOMY,
IDLE CREW cycles between available workers and centers the camera. The Vietnamese
ECONOMY > Quản lý panel pauses the simulation and shows stock, carried cargo,
assigned gatherers (including return trips), and remaining resources at
currently visible sites only. Choose idle or explicitly selected crew and
assign one worker or all of them to a resource type. Deterministic route scoring spreads work
between reachable sites; normal gathering and delivery rules still apply.
Chọn dân rảnh selects all idle workers and centers the camera. ORDERS > Bỏ chọn
clears the selection without stopping workers; tap a visible resource site
to inspect its actual remaining amount and workforce. No new save fields.
SQUADS has
three persistent control groups: SET stores the current selection; SELECT
recalls its surviving units. Keyboard Ctrl+1/2/3 and 1/2/3 provide the same
functions; Space toggles pause. Recall buttons show the number of surviving
units in each group. Groups reset on a new match, but restore from v5 and later saves.
The **Đội quân > ĐH** button cycles compact (previous behavior), line
(up to five abreast) and column (up to five deep). Multi-unit movement,
attack-move and patrol orient destination slots along the direction of
travel. Blocked/out-of-bounds slots seek nearby reachable cells without
taking an assigned ideal slot; the HUD reports the accepted/eligible count.
Compact movement and patrol prefer the shortest reachable slot in each
successive ring around the destination. Crew are excluded from combat orders.
Units move independently and check separation along the full movement segment.
Active routes and patrol
endpoints and the current formation preference are saved with the v5 and later formats.
Earlier saves restore compact formation and no selection or groups.
**Đội quân > Quân đội** pauses the match and lists the living units of
each type, selected/idle/wounded counts and total health. Select by type,
all combat units or wounded combat units (at most half health).
Về căn cứ sends the selected combat units toward distinct reachable cells
near their own core, without healing them. Some units may wait if blocked.
Set idle behavior to Tự vệ (fire at enemy units in range), Công kích
(also fire at buildings when no enemy unit is in range), or Thụ động
(no automatic idle fire). Explicit attack, attack-move and patrol override
the idle setting. Ranged units pick the nearest reachable cell within weapon
range and can switch firing cells when another unit blocks their approach.
Melee units choose approach cells within reach of the target's actual position,
including when the target is between tile centers. Select combat units and
choose **Đội quân > Hộ tống**, then tap a friendly unit. Escorts follow
through nearby walkable cells and give way to the target's next step.
While close, they fire at hostile units in range. **Dừng**, a replacement
order or loss of the escort target ends the order. Active escorts use
save v15; matches without them retain their previous save layout.
Select an unfinished or damaged friendly building and choose
**Xây dựng > Gọi dân rảnh** to assign nearby reachable idle crew, limited by
the free approach slots and existing assigned crew. Repairs use normal wood
costs. **Hủy xây** shows the refund for an unfinished site; tap the same
action again to confirm. Only the unbuilt share of the initial cost is returned
(rounded down). Completed buildings cannot be canceled, and released crew
keep their cargo.
Selected
units show the explored portion of their route. Each mission has a distinct
terrain palette, coherent grass/earth patches, surface texture, fog and
rippled shores. Original frontier-style vector artwork depicts timber and
stone buildings, leafy trees, ore and supply caches, human workers and
combatants, and wheeled equipment. Construction frames track build progress;
flags, four-direction front/back unit poses, rotating wagon wheels, animated
water glints, movement and reachable work targets animate. Actual
armor-adjusted combat hits capture the impact coordinate and lethal status
before a target moves or is removed; distinct melee, arrow, siege and tower
effects use a bounded transient history (up to 256 hits, 8/16 ticks).
Both endpoints must be visible, and expired effects disappear; no simulated
projectile changes the combat rules. The effect history is not serialized and is cleared on load/reset.
SDL terrain meshes are cached between camera/map/visibility changes, offscreen
sprites are culled using full sprite bounds, and the depth-sorted visible
entity art and health bars are batched into one mesh with simple fallback.
No imported data
changes the playable artwork. Tap visible sprite bodies/roofs
as well as their ground footprint to select or interact. The MATCH tab contains
PAUSE/RESUME, RESTART, SAVE, LOAD, SOUND, MISSIONS and GUIDE.
The GUIDE pauses time without changing the match's pause setting.
The context HUD shows selected-unit orders and health, building construction
or active queue progress, and research progress. Research buttons show
the projected next level and exact prepaid cost, accounting for pending
research. The **Nghiên cứu > Kế hoạch** planner pauses the match and has
four tabs:
- Research: four jobs maximum (one active, three waiting). Pending
  levels and prices are calculated in sequence; future unlocks are not
  applied to gameplay until completion. Cancel from a selected job to
  the end of the queue for a full refund of those jobs; earlier progress
  and costs are preserved. Canceling an active job loses its progress.
- Training: enqueue one or up to three of a unit type, showing the actual
  permitted count before payment based on available stock, population,
  tier, and producer slots. Automatically distribute the jobs among
  compatible producers, or limit them to the selected producer.
  Also accessible via **Huấn luyện > Sản xuất > Lô huấn luyện**.
- Budget: show stock currently available and costs already paid for
  unfinished research and unit training, without double-counting or
  including construction. These are local player data only.
- Trade: choose different resource types and exchange 10 for 6 or 30 for
  18, paid from actual stock (40% fee). Requires a completed tier-2 exchange
  station; the ready station with the lowest ID is picked automatically.
  Each station has a five-game-second cooldown, even across saves. The
  planner pauses gameplay, so resume the match to advance the cooldown.
  Open directly via **Kinh tế > Trao đổi**; construct via **Xây dựng > Trạm đổi**.

**Xây dựng > Trạm y tế** is a tier-2 clinic. Once completed, it heals a
friendly wounded unit within three tiles by up to six HP per game second,
consuming one provision per treatment. It prioritizes the lowest health
fraction, then stable unit ID; no payment for full health, no resurrection,
and no free treatment when stock is exhausted. In **Đội quân > Quân đội**,
select wounded troops and choose **Đến trạm y tế** to send them to distinct
reachable cells near a completed clinic. Orders must walk the actual route;
healthy troops, workers and enemies are not evacuated. The larger battlefield's
Veteran AI may construct and use these facilities in the late game using
normal costs and prerequisites.

Cost strips turn red if the stockpile is insufficient. Sounds are original short
synthesized feedback effects, including distinct melee, arrow, siege and tower
cues. They are rate-limited and independent of all imported media.

**Trận đấu > Tốc độ** cycles 1×, 2× and 0.5×. The simulation
still runs fixed 20-Hz game ticks; speed changes only the wall-clock pacing.
Pause, modal screens and Android suspension discard accumulated wall time.
A new match starts at 1×; loading restores the saved speed.

**Trận đấu > Thống kê** opens three local report tabs; a dedicated
post-match button also opens the final report. Income separates actual
delivered cargo from exchange receipts; expenses show gross payments and
refunds separately, including building/production/research payments,
repairs, exchanges and clinic treatments. Military statistics record
successful training, completed construction and research, lost and defeated
units, lost and destroyed structures and actual damage after armor and
overkill limits. Starting entities and stock are not counted as production
or income; canceled sites are not counted as combat losses. The opponent's
report is hidden until the match ends. Viewing reports pauses game time
without modifying manual pause. All counters are measured by the simulation,
not inferred from current stock or surviving objects.

The separate, app-private manual and automatic save slots use a versioned
little-endian format with a checksum, bounded decoding and temporary-file
replacement. Version 5 also records the three control groups, selected owned
units or building, and formation; stale/dead unit IDs are omitted on write.
Pending touch targeting modes are cleared on load to avoid stray commands.
Version 6 additionally preserves the idle stance of each living unit.
Version 7 adds three waiting research slots per team with strict
sequence, enum and remaining-duration validation. Versions 1–6 remain
readable with no queued research; versions 1–5 default to Tự vệ.
Version 8 supports mission-specific board dimensions and fog size. Versions
1–7 remain readable on the original boards. Version 9 adds the two building
IDs and bounded service cooldowns; v1–v8 saves remain readable. Older APKs
cannot read v9 saves. Version 10 adds the Signal Network mission and its
uninterrupted hold timer; v1–v9 saves remain readable. Version 11 stores the
chosen speed and bounded 64-bit measured statistics. V1–v10 saves default to
1× and explicitly mark the statistics coverage start at the loaded tick,
rather than inventing earlier totals. Save v12 stores pending movement destinations. Versions v1–v11 load with empty movement queues. Older APKs cannot read v12 saves.
Version 4 records active patrol endpoints. Version 3
preserves difficulty and mission, and versions 1 and 2 restore as Standard
(version 1 starts in Outpost). Autosave every 30 seconds of gameplay, when leaving the field
for the map library, on app background/quit, and at match completion.
Returning from the Android background or a temporary loss of focus resumes a
previously running match automatically, without replaying time spent away.
The local data library and guide also stop time while open; a manually paused
match stays paused. A valid autosave restores paused after a cold launch.
Use the visible RESUME MATCH button or MATCH > RESUME. LOAD requires confirmation;
invalid or unsupported saves never replace the running match. A failed
autosave disables automatic writes until the user explicitly saves, loads
or starts a new match. Manual saves are never changed by autosave. Temporary
file replacement protects against partial writes; power-loss durability
is not guaranteed.

Units plan around live occupancy and maintain minimum center spacing.
Group moves reserve distinct goal cells, new units rally to available nearby
cells, and workers prefer reachable free delivery approaches. Temporarily
blocked routes wait and replan; tightly packed dead ends can still require
manual routing. Legacy saves containing overlapping units can be opened and
the units separate when moved.

This is a playable **prototype**, not a complete RTS: more advanced crowd
coordination, richer AI, branching campaigns, balance and real-device usability
testing remain incomplete. No classic assets or historical scenarios are used
as gameplay content.

### Read-only map library

Use the highlighted DATA / IMPORT button in the field (DATA LIBRARY when
a local copy is available), then IMPORT DATA or IMPORT ZIP OR FOLDER to open
the Android picker. Copying and validation display local processed bytes and
retained file counts, not a guessed percentage. Failed/canceled replacements
leave previously valid imported data intact. Existing local files are detected
at launch, but scanning and sample resource decoding are deferred until the
library is opened; the active RTS does not switch screens on normal startup. The library displays decoded terrain and object locations
for compatible imported scenarios and resource diagnostics, not playable
scenarios. The flat terrain renderer rejects frames whose opaque shape does
not match its diamond footprint.

Run the synthetic UI/terrain layout checks on a development host with:
```
g++ -std=c++17 -I app/src/main/cpp tools/test_prototype_layout.cpp -o /tmp/test-prototype-layout
/tmp/test-prototype-layout
```
These checks do not build an Android APK or run an emulator.

The map library also indexes compatible members of classic CPN/CPX containers
without extracting them to separate files. SCN/SCX and CPN/CPX buttons jump
between the standalone and campaign map groups. The **Danh sách** button
opens a paged list of map filenames, member numbers, dimensions and object
section status. Filter standalone maps, campaign members or maps without
decoded object sections; touch a row to preview it. Opening a campaign
member rereads the bounded archive directory and verifies the member number,
offset and length against the index before decoding. These are still preview-only
maps; mission objectives, triggers and progression are not implemented.

Open **FILE CHECKS** in the data library for the results of the background scan of local imported data:
- DAT: bounded raw-DEFLATE validation and classic version header for
  `empires.dat`; other DAT files are counted separately as auxiliary files
  (their formats are not interpreted). The CATALOG page parses sound and
  graphic metadata from each compatible database and counts unique resource
  IDs found in valid SLP headers or PCM WAV entries in local DRS archives.
  It looks in the same directory and, for a data2 database, its sibling data
  directory. Matches are availability checks, not proof of renderer or audio
  behavior or engine loading precedence.
  **Mã tham chiếu** lists actual parsed SLP/WAV IDs and counts matching checked
  headers; filter by kind, not-found IDs, matching invalid headers or IDs found more than once. Multiple
  matches are reported, not silently resolved; incomplete scans can miss
  otherwise available files.
  **Chi tiết DAT** opens a read-only inspector when the compatible VER 3.7
  database can be traversed to the exact end of the inflated file. It lists
  terrain slots and SLP header matches, civilization groups, unit record
  slots and IDs, selected stats/costs/graphics, attack and armor classes,
  technologies, and raw effect commands. Unit entries can repeat across
  civilization groups. Unsupported/truncated sections report the last
  section and byte offset; no partially decoded record list is published.
  Uninterpreted fields, task execution, effect semantics, research rules
  and original map generation remain unimplemented.
  **Đối chiếu DAT** in the map library compares terrain slots and object
  types against a chosen DAT, distinguishing unit array slots from record
  IDs, across all civilization groups. It does not infer the player's group,
  the asset selected by the original engine, or whether a map is playable.
- DRS: validated directory and resource byte ranges, with SLP header and PCM
  WAV checks. The scanner additionally checks SLP frame dimensions, row table
  bounds, edge widths and nonempty-row command offsets under a 10-million-row
  scan budget. Valid/invalid/budget-limited assets are counted separately;
  valid row metadata does not prove pixel command streams fully decode.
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

**Chi tiết** in FILE CHECKS lists each recognized file's relative path, size,
and check status; filters separate DAT, DRS, maps, audio, scripts and files
needing attention. Unsupported or auxiliary formats, partial structural
checks, oversized files and read errors have distinct labels. The list
contains metadata only and never exports assets.

These counts describe structural compatibility, not gameplay readiness.
Unsupported variants and read errors are reported separately from decoded maps.
The scan reads at most 10,000 directory entries and size-limits each file and
inflated DAT/scenario. The reference index is capped at 64 databases and
200,000 media/reference IDs each; the lists are capped at 4,096 WAVs,
512 MIDI previews and 2,048 script metadata records. MIDI validation is
bounded to 500,000 events, 4,096 tracks and 16,384 tempo records per file.
See the [standard MIDI file description](https://midi.org/standard-midi-files)
and [Android supported formats](https://developer.android.com/media/platform/supported-formats).
The DAT prefix and metadata section layouts are checked against the pinned
[genieutils serializers](https://github.com/Tapsa/genieutils/tree/6c4a05ab307dd8137b08618bb8cf00596455f9ef/src/dat).
The detailed parser limits each file to 32 MiB of inflated data, 32,768
unit records, 200,000 combat entries and 200,000 effect commands; aggregate
retention limits are 64 MiB of decoded input, 100,000 unit records, 32,768
technologies and 600,000 entries each for combat and effect commands.
An exceeded retention budget marks the scan incomplete. No game data is
written to CI, logs or the APK by the inventory scanner.
MIDI playback uses a temporary copy in app-private cache solely to provide
an open file descriptor to the Android decoder and unlinks it immediately
after initialization (or cleans it up on failure/stop).

The ARM64 APK workflow runs synthetic host engine, parser and layout regression tests
before building. To run the native inventory tests locally:
```
g++ -std=c++17 -Wall -Wextra -Werror -I app/src/main/cpp tools/test_resource_inventory.cpp app/src/main/cpp/resource_inventory.cpp -lz -o /tmp/test-resource-inventory
/tmp/test-resource-inventory "$(mktemp -d)"
```

Run the deterministic field match tests locally:
```
g++ -O2 -std=c++17 -Wall -Wextra -Werror -I app/src/main/cpp tools/test_rts_match.cpp -o /tmp/test-rts-match
/tmp/test-rts-match
g++ -O2 -std=c++17 -Wall -Wextra -Werror -I app/src/main/cpp tools/test_rts_save.cpp -o /tmp/test-rts-save
/tmp/test-rts-save "$(mktemp -d)"
g++ -O2 -std=c++17 -Wall -Wextra -Werror -I app/src/main/cpp tools/test_rts_missions.cpp -o /tmp/test-rts-missions
/tmp/test-rts-missions
g++ -O2 -std=c++17 -Wall -Wextra -Werror -I app/src/main/cpp tools/test_rts_ai.cpp -o /tmp/test-rts-ai
/tmp/test-rts-ai
g++ -O2 -std=c++17 -Wall -Wextra -Werror -I app/src/main/cpp tools/test_rts_crowd.cpp -o /tmp/test-rts-crowd
/tmp/test-rts-crowd
g++ -O2 -std=c++17 -Wall -Wextra -Werror -I app/src/main/cpp tools/test_rts_patrol.cpp -o /tmp/test-rts-patrol
/tmp/test-rts-patrol
g++ -O2 -std=c++17 -Wall -Wextra -Werror -I third_party/SDL/include -I app/src/main/cpp tools/test_rts_visual.cpp -o /tmp/test-rts-visual
/tmp/test-rts-visual
```

## Importing game data


Install the ARM64 APK. From an Android file manager, open or share your own compatible data ZIP with the app. The app validates and imports the archive in private storage without opening the in-game data picker. If a valid installed data set already exists, it is reused rather than replaced. You can also use DATA / IMPORT > IMPORT DATA to import or replace a ZIP or folder manually. Import is optional for the independent RTS.

The downloaded CI ZIP contains the APK and installation instructions, never proprietary game data. See [Vietnamese installation instructions](docs/INSTALL_VI.txt).

## Build

GitHub Actions builds an ARM64 debug APK artifact named aoe-android-arm64-debug-apk. No emulator is booted or tested.

## Legal notice

The repository does not contain Microsoft's proprietary game files. The optional read-only inspector accepts only data supplied locally by users from their own lawful copies. Do not commit copyrighted assets to this repository.

### Android device diagnostic
Debug builds accept `adb shell am start -n com.batpham.aoe.debug/com.batpham.aoe.MainActivity --ez aoe_device_test true` after force-stopping the app. Read `AOE_DEVICE_TEST` in logcat. Six isolated deterministic engine scenarios run without touching saved matches; this is not a touch-input or GPU benchmark. Normal startup follows the diagnostic.
