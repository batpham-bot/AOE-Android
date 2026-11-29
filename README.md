# AOE Android

An Android-native project exploring a standalone mobile implementation of classic Age of Empires (1997) and The Rise of Rome.

## Current status

**Milestone 1 complete: Android bootstrap builds successfully.** The repository contains an Android Gradle application, a landscape startup screen, an ARM64 C++17 JNI library, and a GitHub Actions workflow. The first debug APK was built and uploaded successfully. This is a technical bootstrap, not a playable game yet.

## Goals

- Run natively on Android without a Windows emulator.
- Preserve the original game's visual style while supporting higher display resolutions.
- Support touch controls, with optional mouse, keyboard, and gamepad input.
- Work offline once the required game data is supplied.
- Build incrementally toward classic skirmish and campaign gameplay.

## Technical direction

The candidate engine reference is [FolkertVanVerseveld/aoe](https://github.com/FolkertVanVerseveld/aoe), an Apache-2.0 C++17 reimplementation. Its current build uses SDL2, SDL2_mixer, desktop OpenGL, Dear ImGui SDL2/OpenGL backends, and git submodules. The source contains a conditional OpenGL ES 2.0 path, but the full project still has desktop OpenGL, window-system, filesystem, and platform integration requirements. See [Android port plan](docs/ANDROID_PORT_PLAN.md).

## Build

The GitHub Actions workflow named Android APK builds a debug APK on pushes to main or android-bootstrap, pull requests to main, and manual dispatches.

After a successful run, download the artifact named aoe-android-debug-apk from the workflow run's Artifacts section.

## Game data and legal notice

This repository does not include Microsoft's proprietary game files, executable, artwork, audio, campaigns, or other copyrighted assets. A user must supply game data obtained from a lawful copy of the game. Do not upload or commit copyrighted game data to this repository.

## Roadmap

1. [x] Create Android Gradle and NDK bootstrap.
2. [x] Add automated debug APK workflow.
3. [x] Verify the first CI debug APK build.
4. [x] Audit upstream Android compatibility.
5. [ ] Integrate SDL2 and SDL2_mixer for Android.
6. [ ] Port rendering to OpenGL ES and validate input/audio.
7. [ ] Add a lawful game-data picker and data validation.
8. [ ] Implement touch-friendly selection, camera, menus, and gameplay controls.
9. [ ] Integrate and test gameplay systems incrementally.

## Contributions

Keep source code and build scripts in this repository. Do not commit secrets, signing keys, proprietary game data, or copyrighted assets.
