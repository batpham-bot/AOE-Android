# AOE Android

An Android-native project exploring a standalone mobile implementation of classic Age of Empires (1997) and The Rise of Rome.

## Project status

**Planning / repository bootstrap.** No game engine source has been ported yet, and no APK is available.

## Goals

- Run natively on Android without a Windows emulator.
- Preserve the original game's visual style while supporting higher display resolutions.
- Support touch controls, with optional mouse, keyboard, and gamepad input.
- Work offline once the required game data is supplied.
- Build incrementally toward classic skirmish and campaign gameplay.

## Technical direction

The open-source [FolkertVanVerseveld/aoe](https://github.com/FolkertVanVerseveld/aoe) project is being evaluated as a possible engine reference. Android support will require an appropriate SDL2/NDK integration and an OpenGL ES rendering path. Compatibility and scope must be verified before adopting code.

## Game data and legal notice

This repository does not include Microsoft's proprietary game files, executable, artwork, audio, campaigns, or other copyrighted assets. A user must supply game data obtained from a lawful copy of the game. Do not upload or commit copyrighted game data to this repository.

## Development roadmap

1. Establish the Android build environment and verify the upstream engine's build requirements.
2. Create a minimal Android app shell and native build workflow.
3. Integrate a legally supplied game-data directory.
4. Bring up rendering and basic input on Android.
5. Implement touch-friendly selection, camera, menus, and gameplay controls.
6. Add and validate gameplay systems incrementally.

## Contributions

Keep source code and build scripts in this repository. Do not commit secrets, signing keys, proprietary game data, or copyrighted assets.
