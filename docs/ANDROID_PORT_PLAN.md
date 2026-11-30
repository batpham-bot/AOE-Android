# Android port plan

## Current implementation

- Android application uses SDL2 and native C++17.
- GitHub Actions builds an ARM64 APK only; no Android emulator is started.
- DRS lookup, JASC-PAL parsing and SLP 2.0N decoding are compiled into the native library.
- Android Storage Access Framework folder import copies supported game data into app-private storage.
- After import, the native renderer attempts to decode and display sample SLP resource 177 from the base graphics archive.

## Import flow

1. On first launch, choose the folder containing the user's own Age of Empires installation (the folder containing data/data2, or its parent).
2. The app copies .drs, .dat, .cpx, .scn, .ai and .per files into app-private storage.
3. The app locates Interfac.drs and graphics.drs, reads palette 50500 and decodes sample sprite 177.
4. Imported files remain private to the app; nothing is uploaded to GitHub.

## Remaining work

1. Verify the sample sprite and palette mapping against the user's exact edition.
2. Render terrain, units, buildings and animation frames from real SLP resources.
3. Parse Empires.dat and scenario/campaign metadata.
4. Integrate map generation, movement, pathfinding, combat, economy, AI and campaigns.
5. Add audio, save/load and touch-friendly RTS controls.
6. Validate on a physical ARM64 Android phone.

## Limitations

This is still a technical prototype, not a playable Age of Empires game. The sample sprite integration is only a first runtime resource proof. Shadow rendering, full animation timing, terrain composition and gameplay are not implemented.

## Legal and packaging

Do not commit Microsoft's proprietary executables, graphics, audio, campaigns or other game assets. Users must supply files from a lawful copy. Third-party licenses and notices must be retained.
