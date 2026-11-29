# Android port plan

## Verified upstream constraints

The candidate upstream project is [FolkertVanVerseveld/aoe](https://github.com/FolkertVanVerseveld/aoe), licensed under Apache-2.0. Its current CMake project is C++17 and depends on SDL2, SDL2_mixer, desktop OpenGL, and Dear ImGui SDL2/OpenGL backends. It also uses git submodules.

The upstream README currently describes support for Windows, macOS, and selected Linux distributions. It explicitly characterizes gameplay as basic and multiplayer-focused; computer players primarily gather resources and do not provide a complete single-player AI. Therefore this is a candidate codebase, not a ready-made Android game.

## Source audit findings

- The engine has an existing conditional OpenGL ES 2.0 path in its SDL context setup and ImGui renderer selection. This is useful, but does not make the whole project Android-ready.
- The top-level CMake file still calls desktop OpenGL discovery and links desktop OpenGL libraries.
- The SDL platform layer includes SDL system-window-manager APIs and has desktop window/display/fullscreen assumptions.
- The Linux URL-opening implementation inspects /proc, launches desktop browsers, and uses POSIX process APIs; Android needs a Java/Android intent bridge or a no-op fallback.
- The current build uses Dear ImGui SDL2/OpenGL backend files and vendored git submodules; the Android build must select an ES2-compatible backend and ensure all submodules are fetched correctly.
- Audio depends on SDL2_mixer and must be validated against Android-supported codecs and the Android audio backend.
- Game data loading currently assumes desktop filesystem paths. Android needs a Storage Access Framework picker and a persistent URI or app-private copied directory.

## Porting work required

1. Keep the Android app shell and native build isolated from upstream until dependencies are audited.
2. Build SDL2 for Android through its supported Android project/NDK integration.
3. Build or configure SDL2_mixer for Android with a tested decoder set.
4. Replace desktop OpenGL assumptions with an OpenGL ES 2.0 renderer path and validate shader compatibility.
5. Adapt SDL platform code, system-window-manager calls, URL opening, lifecycle pause/resume, and filesystem access.
6. Select the correct Dear ImGui SDL2/OpenGL ES backend and remove desktop-only dependencies from the Android target.
7. Add Android Storage Access Framework support so players can select game data from a lawful copy.
8. Keep proprietary game data outside Git and outside distributed APK artifacts.
9. Add touch input: tap selection, drag selection, two-finger camera movement/zoom, context actions, and a compact command interface.
10. Test on physical ARM64 devices before declaring the port playable.

## Current milestone

- [x] Android Gradle project
- [x] Java activity and landscape bootstrap screen
- [x] C++17 JNI library
- [x] GitHub Actions debug APK workflow
- [x] First CI debug APK build passed
- [x] Inspect upstream CMake, SDL, renderer, and OS dependencies
- [ ] SDL2 Android integration
- [ ] SDL2_mixer Android integration
- [ ] OpenGL ES renderer build and validation
- [ ] Android lifecycle and file access adaptation
- [ ] Game data selection and validation
- [ ] Touch controls
- [ ] Gameplay integration

## Important limitation

The current APK is only a technical bootstrap: it confirms that the Android shell, ARM64 native library, and CI toolchain compile. It does not contain the Age of Empires game engine or proprietary game assets and is not playable yet.
