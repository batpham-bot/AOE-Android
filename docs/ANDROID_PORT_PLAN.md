# Android port plan

## Verified upstream constraints

The candidate upstream project is [FolkertVanVerseveld/aoe](https://github.com/FolkertVanVerseveld/aoe), licensed under Apache-2.0. Its current CMake project is C++17 and depends on SDL2, SDL2_mixer, desktop OpenGL, and Dear ImGui SDL2/OpenGL backends. It also uses git submodules.

The upstream README currently describes support for Windows, macOS, and selected Linux distributions. It explicitly characterizes gameplay as basic and multiplayer-focused; computer players primarily gather resources and do not provide a complete single-player AI. Therefore this is a candidate codebase, not a ready-made Android game.

## Porting work required

1. Keep the Android app shell and native build isolated from upstream until dependencies are audited.
2. Build SDL2 for Android through its supported Android project/NDK integration.
3. Replace desktop OpenGL assumptions with an OpenGL ES-compatible renderer path.
4. Audit SDL2_mixer, ImGui backends, platform APIs, filesystem paths, threading, and asset loading.
5. Add Android Storage Access Framework support so players can select game data from a lawful copy.
6. Keep proprietary game data outside Git and outside distributed APK artifacts.
7. Add touch input: tap selection, drag selection, two-finger camera movement/zoom, context actions, and a compact command interface.
8. Test on physical ARM64 devices before declaring the port playable.

## Current milestone

- [x] Android Gradle project
- [x] Java activity and landscape bootstrap screen
- [x] C++17 JNI library
- [x] GitHub Actions debug APK workflow
- [ ] Verify CI build
- [ ] SDL2 Android integration
- [ ] OpenGL ES renderer port
- [ ] Game data selection and validation
- [ ] Touch controls
- [ ] Gameplay integration

## Important limitation

A successful bootstrap APK only proves that the Android shell and native toolchain compile. It does not contain the Age of Empires game engine or proprietary game assets and is not playable yet.
