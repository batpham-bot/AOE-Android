# AOE Android

A native Android project exploring a mobile implementation of classic Age of Empires (1997) and The Rise of Rome, without a Windows emulator.

## Current status

**Milestone 2: SDL2 Android integration is being tested.** The project now pins the official SDL2 2.30.10 source, uses SDL's Android activity, builds SDL2 with the Android NDK through CMake, and includes a temporary touch-enabled tile-map renderer. The GitHub Actions build is the next verification gate. This is not yet a playable AOE port.

## Current Android architecture

- Android Gradle application, landscape orientation, ARM64.
- Official SDL2 Java activity and native library, sourced from `third_party/SDL`.
- Native entry point: `SDL_main` in `libmain.so`.
- Temporary tile-map scene to validate rendering and touch selection.
- Candidate AOE source pinned in `upstream/aoe`.

## Build

The **Android APK** GitHub Actions workflow checks out the pinned submodules, builds the debug APK, and uploads the `aoe-android-debug-apk` artifact.

## Engine port status

The upstream AOE project still requires Android-specific CMake, OpenGL ES, audio, lifecycle, filesystem, and input work. See [Android port plan](docs/ANDROID_PORT_PLAN.md).

## Game data and legal notice

This repository does not include Microsoft's proprietary game files, executable, artwork, audio, campaigns, or other copyrighted assets. Users must supply game data obtained from a lawful copy. Do not upload or commit copyrighted game data to this repository.

## Roadmap

1. [x] Android Gradle / NDK bootstrap and CI APK.
2. [x] Pin upstream AOE engine and SDL2 source.
3. [x] Integrate SDL's Android activity and a native SDL test scene.
4. [ ] Verify SDL2 build and install on a physical phone.
5. [ ] Integrate Android audio.
6. [ ] Port AOE engine sources and OpenGL ES rendering.
7. [ ] Add lawful game-data picker.
8. [ ] Implement touch-friendly RTS controls and gameplay.

## License notes

This repository combines independent open-source components. See the license files in each upstream submodule. Do not remove third-party notices.
