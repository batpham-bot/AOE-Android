# Android automated testing

## CI pipeline

Every push to `main` or `android-bootstrap`, pull request to `main`, and manual workflow dispatch runs:

1. Build the debug APK with both `arm64-v8a` (physical Android phones) and `x86_64` (hosted Android Emulator).
2. Boot an Android 15 / API 35 x86_64 Pixel 2 emulator on GitHub Actions.
3. Install the APK, launch `com.batpham.aoe.debug`, wait 15 seconds, capture a screenshot and Logcat.
4. Fail the smoke test if the app process exits or a fatal Java/native crash signature is detected.
5. Upload the APK and the emulator report as separate workflow artifacts.

## What this test does not prove

This is a startup smoke test, not a gameplay test. It does not prove that the full Age of Empires engine, game assets, audio, campaigns, AI, touch controls, or long-session performance work. The current app is still an SDL2 renderer prototype.

## Physical-device validation

The ARM64 library remains in the same APK. Before a release candidate is treated as device-validated, install it on the user's iQOO Android 16 phone and verify:
- app launch and landscape rendering;
- touch response;
- pause/resume and screen rotation/lifecycle behavior;
- sustained performance and thermal behavior.

The hosted emulator cannot certify behavior on OriginOS or the physical device.
