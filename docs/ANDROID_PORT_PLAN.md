# Android port plan

## Current direction

The project is building a native Android implementation of classic Age of Empires (1997) and Rise of Rome. The Android app uses official SDL2 as its platform layer. The candidate open-source gameplay engine remains a separate porting target and has not yet been integrated.

## Android foundation

- SDL2 is pinned as a Git submodule at the official 2.30.10 release.
- The app uses SDL's official Android activity and builds with the Android NDK.
- The target APK ABI is ARM64 only.
- GitHub Actions builds the APK; it does not boot or test an Android emulator.
- A temporary touch-enabled tile-map renderer remains in place pending resource and engine integration.

## Resource pipeline

- DRS archive lookup and classic SLP 2.0N frame decoding are implemented in a native C++ resource module.
- The native decoder is compiled into the Android library but is not yet connected to an in-app game-data picker or the scene renderer.
- Palette resource 50500 from Interfac.drs is expected to be supplied from the user's own game installation.
- Do not commit proprietary DRS archives, executables, audio, or extracted art to this public repository.

## Next engine port tasks

1. Add Android Storage Access Framework import for user-provided game data.
2. Load DRS archives and palette data into the native resource layer.
3. Render decoded SLP sprites in SDL with correct hotspot positioning, palette/player colors, and alpha handling.
4. Parse Empires.dat and scenario/campaign metadata.
5. Port gameplay systems: map, terrain, units, buildings, animation, pathfinding, UI, AI and campaign flow.
6. Add audio support and touch-friendly RTS controls.
7. Validate on a physical ARM64 Android device before claiming the game is playable.

## Current limitations

The app is not yet playable Age of Empires. The current scene is a temporary renderer/input prototype. The SLP module handles classic 2.0N frames and intentionally omits shadow rendering and full Genie animation/gameplay semantics. Android game-data import and runtime sprite rendering remain to be implemented.

## Legal and packaging constraints

Do not commit Microsoft's proprietary executable, graphics, audio, campaign files, or other copyrighted game assets. Users must provide game data from a lawful copy. Retain the license notices for SDL2 and any other third-party components.
