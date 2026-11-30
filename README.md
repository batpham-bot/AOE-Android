# AOE Android

Native Android engineering prototype for a mobile implementation of Age of Empires (1997) and The Rise of Rome.

## Current status

- SDL2 Android app using native C++17.
- ARM64 APK build; GitHub Actions does not run an Android emulator.
- Native DRS/JASC-PAL/SLP 2.0N resource decoder.
- Android folder picker imports the user's own game archives into app-private storage.
- The renderer attempts to display a sample SLP sprite after import.

This is not yet a playable game. The current map is still a renderer/input prototype; full gameplay, terrain, units, AI, campaigns and audio remain future work.

## Importing game data

On first launch, choose the folder containing the Age of Empires installation (the folder containing data and data2, or its parent). The app copies supported .drs, .dat, .cpx, .scn, .ai and .per files to its private storage. It does not upload them.

## Build

GitHub Actions builds an ARM64 debug APK artifact named aoe-android-arm64-debug-apk. No emulator is booted or tested.

## Legal notice

The repository does not contain Microsoft's proprietary game files. Users must supply game data from a lawful copy. Do not commit copyrighted assets to this repository.
