# Android port plan

## Current direction

The project is using the Apache-2.0 [FolkertVanVerseveld/aoe](https://github.com/FolkertVanVerseveld/aoe) reimplementation as a candidate gameplay engine, and the official [SDL2](https://github.com/libsdl-org/SDL) source as the Android platform layer.

## SDL2 Android milestone

- SDL2 is pinned as a Git submodule at the official 2.30.10 release.
- The Android app uses SDL's official `SDLActivity` Java implementation from that pinned source.
- SDL2 is built from source with the Android NDK through CMake.
- The native app entry point is `SDL_main` in `libmain.so`.
- A temporary touch-enabled tile-map renderer is included to validate the SDL Android surface, renderer and input path.
- GitHub Actions checks out the pinned submodules before building.

This is a platform integration test, not Age of Empires gameplay. The tile map is temporary test rendering and contains no proprietary game art.

## Upstream engine compatibility findings

The candidate AOE engine is C++17 and uses SDL2, SDL2_mixer, desktop OpenGL, Dear ImGui SDL2/OpenGL backends, and git submodules.

- It has a conditional OpenGL ES 2.0 path in parts of the SDL context and ImGui renderer setup.
- Its top-level CMake still performs desktop OpenGL package discovery and links desktop OpenGL libraries.
- Its SDL platform layer contains desktop window-system, fullscreen, URL-opening and filesystem assumptions.
- Its audio path depends on SDL2_mixer and needs Android codec/backend validation.
- Its data loader assumes desktop filesystem paths; Android needs a Storage Access Framework picker and persistent app-readable data.
- The upstream README describes desktop platforms and basic multiplayer-focused gameplay; it does not provide a complete single-player AI/campaign implementation.

## Next engine port tasks

1. Build SDL2 on Android and verify the SDLActivity / JNI / CMake integration.
2. Add SDL2_mixer for Android and test audio codecs.
3. Create an Android-specific CMake target for the AOE engine sources rather than using the desktop top-level target.
4. Remove desktop OpenGL package discovery and link the Android OpenGL ES libraries.
5. Select the Dear ImGui OpenGL ES backend and compile only required backend sources.
6. Guard or replace desktop system-window-manager and URL-opening calls.
7. Adapt app pause/resume, filesystem and game-data loading.
8. Add a Storage Access Framework picker for legally supplied game data.
9. Implement touch controls: tap/drag selection, two-finger camera movement/zoom, context actions and compact command buttons.
10. Test on physical ARM64 devices before claiming the engine is playable.

## Milestones

- [x] Android Gradle project and ARM64 JNI bridge
- [x] GitHub Actions debug APK build
- [x] Pin AOE source as a submodule
- [x] Pin official SDL2 2.30.10 source
- [x] Add SDLActivity Java source integration
- [x] Add SDL2 CMake target and SDL_main entry point
- [x] Add temporary touch-enabled SDL renderer test
- [ ] Verify SDL2 Android CI build
- [ ] Install and test on a physical Android device
- [ ] Integrate SDL2_mixer
- [ ] Port AOE engine and OpenGL ES renderer
- [ ] Game-data picker and validation
- [ ] Gameplay and AI integration

## Legal and packaging constraints

Do not commit Microsoft's proprietary executable, graphics, audio, campaign files, or other copyrighted game assets. Users must provide game data from a lawful copy. SDL2 and the candidate engine are separate open-source components; retain their license notices when distributing builds.
