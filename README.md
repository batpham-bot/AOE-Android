# AOE Android

An Android-native project exploring a standalone mobile implementation of classic Age of Empires (1997) and The Rise of Rome.

## Current status

**Milestone 1: Android bootstrap in progress.** The repository now contains an Android Gradle application, a minimal landscape startup screen, a C++17 JNI library, and a GitHub Actions debug-APK workflow. The first CI build still needs to be verified. This is not a playable game yet.

## Goals

- Run natively on Android without a Windows emulator.
- Preserve the original game's visual style while supporting higher display resolutions.
- Support touch controls, with optional mouse, keyboard, and gamepad input.
- Work offline once the required game data is supplied.
- Build incrementally toward classic skirmish and campaign gameplay.

## Technical direction

The candidate engine reference is [FolkertVanVerseveld/aoe](https://github.com/FolkertVanVerseveld/aoe), an Apache-2.0 C++17 reimplementation. Its current build uses SDL2, SDL2_mixer, desktop OpenGL, Dear ImGui SDL2/OpenGL backends, and git submodules. Its documented tested platforms are desktop operating systems, not Android. A port therefore requires a real Android/NDK integration, SDL2 Android setup, an OpenGL ES-compatible renderer, and platform-specific file/input work. See [Android port plan](docs/ANDROID_PORT_PLAN.md).

## Build

The GitHub Actions workflow named Android APK builds a debug APK on pushes to main or android-bootstrap, pull requests to main, and manual dispatches.

After a successful run, download the artifact named aoe-android-debug-apk from the workflow run's Artifacts section.

## Game data and legal notice

This repository does not include Microsoft's proprietary game files, executable, artwork, audio, campaigns, or other copyrighted assets. A user must supply game data obtained from a lawful copy of the game. Do not upload or commit copyrighted game data to this repository.

## Roadmap

1. [x] Create Android Gradle and NDK bootstrap.
2. [x] Add automated debug APK workflow.
3. [ ] Verify the first CI build.
4. [ ] Integrate SDL2 for Android.
5. [ ] Port rendering to OpenGL ES and validate input/audio.
6. [ ] Add a lawful game-data picker and data validation.
7. [ ] Implement touch-friendly selection, camera, menus, and gameplay controls.
8. [ ] Integrate and test gameplay systems incrementally.

## Contributions

Keep source code and build scripts in this repository. Do not commit secrets, signing keys, proprietary game data, or copyrighted assets.
