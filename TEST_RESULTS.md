# Test results

- Native Release host CMake build and CTest passed (1 test executable). Fixtures cover case-insensitive lookup, alternate sector fields, malformed records, duplicate names and unsafe entry names.
- The same test passed with GCC warnings-as-errors and UndefinedBehaviorSanitizer. Android NDK Clang produced an AArch64 ELF object and a static library. Runtime execution on Android was not performed.
- Baseline launcher Flutter analysis and five automated tests passed. Android debug APK built and its signature was verified. The [baseline CI run](https://github.com/mmkhyd48-png/Aura-mp/actions/runs/48856511086) built an unsigned iOS IPA and stopped the Android release job at `sdkmanager`.

## Gameplay acceptance pending

When device builds support a respective subsystem, install the Android ARM64 APK or provisioned IPA(s) on Android, iPhone and iPad. Record device and build version for: launch and engine initialization, world and character rendering, character and vehicle motion, collision, audio and touch. On authorized SA-MP/open.mp and MTA servers, use two devices to check connections, player and vehicle synchronization, resource downloads, custom vehicles/maps/textures, Lua execution, and reconnect. Record install and gameplay results separately for all three device families.
