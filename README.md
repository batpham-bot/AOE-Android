# AOE Android

A native Android project for a mobile implementation of classic Age of Empires (1997) and The Rise of Rome, without a Windows emulator.

## Current status

The project has an SDL2 Android foundation and a native resource-decoding module for DRS archives, JASC palettes, and classic SLP 2.0N sprite frames. It is still an engineering prototype, not a playable game.

## Android architecture

- Android Gradle application with SDL2's official Android activity.
- Native C++17 SDL2 library built with the Android NDK.
- ARM64-only APK target for real Android phones.
- Temporary touch-enabled tile-map scene.
- Native DRS/SLP resource decoder compiled into the app.

## Build

GitHub Actions builds and uploads an ARM64 debug APK. The workflow does not start an Android emulator or run emulator tests. The artifact is named aoe-android-arm64-debug-apk.

## Remaining work

1. Add Android file picker for the user's own game data.
2. Load DRS archives and palette data at runtime.
3. Render real SLP sprites in SDL.
4. Parse Empires.dat, scenario and campaign files.
5. Port game simulation, AI, animation, pathfinding, audio and touch controls.
6. Test on a physical ARM64 phone.

## Game data and legal notice

This repository does not include Microsoft's proprietary game files, executable, artwork, audio, campaigns, or other copyrighted assets. Users must supply game data obtained from a lawful copy. Do not upload or commit copyrighted game data to this repository.

## License notes

This repository combines independent open-source components. See the license files in each upstream submodule. Do not remove third-party notices.
