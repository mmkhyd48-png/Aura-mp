# Test results

## 2026-12-29 — native MTA typed event bridge (base 898c390)

Host Linux x86_64, GCC 14.2.0, CMake 4.5.2, Release. Built only the four
MTA native targets and ran:

```sh
cmake -S native -B build-mta -DBUILD_TESTING=ON -DCMAKE_BUILD_TYPE=Release
cmake --build build-mta --target mta_socket_transport_test mta_session_test mta_wire_codec_test mta_security_providers_test -j2
ctest --test-dir build-mta -R '^mta_(session|socket_transport|wire_codec|security_providers)$' --output-on-failure
```

Result: **4/4 passed**, 0 failures. The enhanced socket test uses an isolated
local UDP test peer and independent fixture-only codec, drives the real shared
`GameplaySession::start_mta` and `tick`, verifies the fixture resource before
emitting readiness, accepts typed spawn and roster events, filters by
interior/dimension, observes outbound movement, and rejects invalid login
ordering, raw payload-as-challenge, premature spawn/roster, incorrect bytes,
malformed spawn, duplicate manifest, readiness failure, late approvals,
oversized cumulative event batches, and stale callbacks across reconnect.
It also verifies remote actor/resource cleanup following invalid roster data.
This is **not stock MTA Blue admission**, not a device test, and not an APK/IPA
build. No official MTA netcode or integrity provider was imported. No public
servers or GitHub Actions were used for this milestone.


## 2026-12-25 independent transport during stalled gameplay

- Diagnostic Android APK installed and connected/spawned on real loopback open.mp; server received SYNC, then session disconnected before touch movement during emulator System UI ANR. No mobile touch or original animation capability claim from that run; Logcat tail missed the early label.
- Added an optional transport-only background pump with a bounded ordered RPC/movement queue and synchronized wire state. Android enables it so actual RakNet/SA-MP receive, acknowledgements and retransmission do not wait for gameplay/frame construction. Overloaded movement events can be coalesced by dropping oldest movement while preserving ordered RPCs; overflow without removable movement fails explicitly.
- Actual real local open.mp server test passed: native game reached Playing, intentionally did not call game service, tick or frame for 25 seconds (longer than the 10-second prior emulator disconnect), then remained Playing another 15 seconds and received actual server chat/dialog. 20/20 CTests passed. New Android runtime remains to be tested. The native original-world movement harness also passed with the background pump enabled, actual server sync/move/dialog, original animation accepted and 34,781 preview triangles. The harness accepts only loopback host or the Android emulator host bridge; it can be built for Android to separate native movement from touchscreen/UI issues.

## 2026-12-25 server-authoritative vehicle reposition

- Explicit SA-MP SetVehiclePos now immediately updates the streamed vehicle including the local driver, resets stale physics and leaves periodic remote sync smoothing separate. SetVehicleZAngle converts server degrees to radians and resets stale vehicle physics.
- Synthetic gameplay tests verify authoritative position/rotation while driving. Real local open.mp original Infernus/Landstalker fixture issued server teleport and angle followed by observed client driving movement (AURA_CAR MOVE_AFTER_TELEPORT, Z 19.88); connection remained Playing. This is native acceptance, not physical mobile or complete vehicle physics. 20/20 CTests passed.

## 2026-12-25 original wheel dummies and vehicle road-height fix

- Native DFF decoder preserves original frame names. Vehicle streaming uses actual original four-wheel dummy world transforms and supplied vehicles.ide wheel scales where available; intact atomics are selected when exact matching damage variants exist (original damaged geometry remains imported).
- Fixed ground-level server vehicle initialization so suspension anchors start above the actual nearby road instead of probing a lower overlapping surface. Repeated the same real local open.mp Infernus/Landstalker server fixture: streamed both original models, drove, actual server motion logged at Z=20.05 over the original road at Z=19.5457 (previous incorrect Z=16.02). Native not Android driving.
- 209/209 original vehicle models still decode; five stock vehicle streaming models passed, including original wheel data for 400 and 411. 20/20 CTests passed including frame name parsing and overlapping road-height initialization.

## 2026-12-25 actual standard vehicle stream and driving

- Official open.mp local server port27781 streamed original models 411 and 400; native world opened the original imported vehicle archive and rendered 54,300 scene triangles. Server seated the player and native game stayed Playing while throttle input ticked; actual server vehicle position changed. However observed server height dropped from 19.5457 to 16.02, so bridge/ground vehicle collision is not yet faithful. Native test only, mobile driving unverified.
- Optional local server fixture and native harness included as source. No assets or third-party server files bundled.

## 2026-12-25 original standard vehicle recovery

- Original private vehicle source contained 209 defined vehicle IDs. Initial bulk conversion accepted only 32; remaining vehicles used compressed clump metadata with stale outer lengths. Exact original geometry and atomic tables were located, validated and container lengths corrected. No missing geometry or bindings were synthesized.
- 209/209 original vehicle models successfully converted and native preview-decoded (1,236,015 aggregate triangles); original material textures recovered from the supplied primary and shared banks. Three synthetic stale-container tests passed. Five original stock model IDs streamed through the actual world network vehicle adapter (400, 411, 522, 487, 556) and each added thousands of real model triangles. Original vehicle IMG/IDE remain private and are not bundled into APKs or GitHub. Full vehicle damage/variant handling and Android driving acceptance remain pending.

## 2026-12-25 Android animation capability diagnostics

- Both current Android ABI libraries built with NDK r28c/API24 including bounded distant LOD, offline/companion character discovery, and fixed animation capability label emitted to Logcat when a private game directory is opened. The label indicates whether the prepared original animation was accepted; no private asset path is logged. Latest diagnostic mobile runtime still pending.

## 2026-12-25 actual server teleport across all four regions

- Real official open.mp local loopback fixture port 27780 spawned four independent native sessions and sent the original map positions for Los Santos, San Fierro, Las Venturas, and countryside. Each session reached Playing, accepted the server teleport, remained grounded after gameplay ticks, and generated actual private world previews (38,201 / 35,514 / 38,449 / 22,603 triangles, respectively).
- Tested with the private expanded 41,870-placement world, original environment and original animated character. This is actual server-native all-city acceptance, not Android device or full map fidelity. The fixture and optional acceptance harness contain no game assets and do not run in CI.

## 2026-12-25 bounded distant LOD coverage

- Original linked LOD objects can now fill a bounded distant ring with at most a quarter of the object slots reserved. Host GLES rendered real private Los Santos world at default budget (40,417 triangles) and 256-object budget (114,765 triangles), both with original actor and environment. Some map gaps remain, including missing collision in a checked street direction; no inferred terrain added.
- 20/20 CTests passed including a linked original-style LOD outside the near radius. Latest Android HUD test is separate and was still in progress.

## 2026-12-25 real local multiplayer movement acceptance

- Official open.mp disposable local server at port 27779, native host actual original private prepared Los Santos world and animated actor: CONNECT, SPAWN, SYNC, dialog response, and server-measured movement from 1910.64 to 1911.16 at original spawn, logged by actual server. Native session then remained connected while walking ticks ran for four seconds. This is a native host test, not Android touch proof.
- Android earlier Java-fix APK connected and spawned on real local server and remained connected approximately 149 seconds. Actual screenshot showed game world behind System UI ANR. Latest terrain/animation APK Android retry is still pending.

## 2026-12-25 native Android HUD responsiveness and lighting

- Render thread keeps mutable session work under its native lock; UI-side status and HUD reads now use atomic snapshots, touch input uses the existing MobileInput mutex directly, queued chat/dialog/textdraw polling returns without taking a busy simulation lock, and a busy audio read supplies silence instead of blocking. Native JNI source compiled with NDK r28c for both Android ARM64 and x86_64. Runtime acceptance pending on these latest builds.
- Original Timecyc light intensity is applied against a camera-independent approximate sun direction; Android GLES and iOS Metal shader sources discard fully transparent texels. Mesa GLES actual private world rendered 98,855 triangles and 608 water triangles with visible improved light on roads and foliage; coverage remains incomplete. iOS source not compiled.
- 20/20 native CTests passed; the renderer verifies that world light does not change with camera direction.

## 2026-12-25 measured original visual bounds

- All 9,727 converted exterior model geometry files produced finite local bounding spheres using their actual atomic frame transforms. Private root-level visual_bounds.dat is accepted by discovery; model geometry bounds are preferred over collision-centred approximations.
- Actual host GLES render with measured bounds, optional 256-object budget and original animated pedestrian drew 98,855 triangles across 204 batches. Visual coverage still incomplete; no full-map fidelity or mobile performance claim. 20/20 native CTests passed including malformed and duplicate model-bound records.

## 2026-12-25 original shared textures and LOD fallback

- Additional user-provided shared texture bank contributed 584 previously unavailable texture names, recovering one original exterior model and seven placements. Expanded import now has 9,727 model files and 41,870 placements (11,387 provisional), 64 model conversion failures.
- Original LOD coverage remains while linked detail models are missing or still loading; rendered parent is suppressed when all child assets are resident. Native 20/20 CTests passed.

## 2026-12-25 real world GLES and terrain coverage corrections

- Software Mesa GLES pbuffer rendered actual private GTA SA geometry, textures, animated character and original water. Warm 64-resident Los Santos sample rendered 50,634 triangles across 110 batches and 608 water triangles; warm GLES draws took about 17–21 ms on the cloud Linux host. Not an Android performance result; missing visual world coverage remains visible.
- GLES now uploads world vertex data once per frame, reuses the water shader, resets nonpersistent VBO bookkeeping, projects real water coordinates through the same camera, and adjusts pedestrian yaw to original +Y forward. Water collision uses only the local triangle, never the global maximum water height. Original collision bounds now extend visual selection for large terrain objects.
- 20/20 native regression suites passed, including camera-relative water, local water level, pedestrian heading and distant-origin terrain bounds. Android Java-fix emulator retry was still in progress when this change was recorded; no claim that this renderer change is installed on that APK.

## 2026-12-25 Android admission and original animation fixes

- Actual open.mp local server, Android emulator x86_64 API28: prior network-fixed APK installed and logged player CONNECT (12:41:51 IST) and SPAWN (12:41:52 IST); GameplayActivity resumed and displayed Playing plus server confirmation. Screenshot also showed Quickstep ANR and blank world, so smooth 3D rendering remains unverified. No public server or stock MTA admission.
- User-supplied IMG contains 148 ANP3 banks. Actual original skin and alternate muscle locomotion clips decoded and animated; grounding/root correction prevents accumulation of horizontal clip translation on top of controller movement. Loaded original 1,209-triangle actor, walked 3.5 m, sprinted 4.5 m and remained grounded in native real-world sample. Original base ped animation bank not supplied. Private prepared character directory was automatically discovered in the real multiplayer session constructor and generated 16,790 preview triangles with the original animated model. The same discovery now runs in offline/companion sessions; actual offline native original character discovery and preview passed.
- Source Android Java monitor fix uses short lifetime leases, letting status and audio calls proceed while GLES draw runs. Host JVM synthetic JNI test verified concurrent render and HUD read, nonblocking close and exactly-once destruction. Java source compiled; updated Java wrapper is not yet tested in an APK. 20/20 native CTests, original animation extraction and static pose Python tests passed.

## 2026-12-25 expanded private world and upright pedestrian

- Original private asset import with optional backup-only streaming IDs: 9,726 model files and 41,863 outdoor placements, including 11,387 lacking independent collision-name corroboration; 65 attempted models failed. 5,155 LOD links retained. These counts are conditional on original backup ID mapping, not proof of full fidelity.
- Native world harness loaded and walked on real terrain in all four original map regions: Los Santos (12,768), San Fierro (6,302), Las Venturas (9,769), countryside/desert (13,024) placements. Native 20/20 CTests passed with safe plus-sign model-name handling.
- An original mobile pedestrian was converted using its actual named skeleton and weighted rest pose, with 1,209 triangles and native vertical bounds 0–1.905 m. Three synthetic pose tests passed. Static only, no animated skinning yet.
- All 10,016 distinct model IDs in the expanded import decoded and produced native model previews. Original vehicle palette parser accepted 126 colours and eight named vehicle pairs. Original weather/time and water data loaded: 307 water polygons, distinct midnight/noon sky colours; all four city/countryside movement checks passed with original environmental and handling data present.
- Full original asset content remains private and is not embedded in APKs or committed.

## 2026-12-25 SA-MP independent network service

- The refreshed x86_64 debug APK installed on the official AOSP software emulator and joined the actual local open.mp server with a private original Los Santos sample (65 placements, 23 models, original pedestrian). The server logged CONNECT but timed out after ten seconds before SPAWN. This is not a passed Android gameplay join. Earlier synthetic-map Android join/spawn proof remains separate.
- Added independent bounded SA-MP servicing to GameplaySession; Android serializes mutable session access with a native mutex and releases it before GLES submission. A dedicated worker can process admission and reliable traffic while the copied frame is drawn, preserving Java handle lifetime. All 20 native CTest suites passed and both Android native libraries compiled.
- Actual local open.mp v1.6.7.3218 acceptance test `samp_network_pump_live` on private original Los Santos terrain, without rendering or simulation ticks: server logged CONNECT and SPAWN and the client stayed Playing for 15 seconds, received chat and dialog. This is a native proof of the independent network service, not a refreshed APK runtime pass. Updated APK runtime validation remains pending.

## 2026-12-25 original actor and vehicle test, Android native package refresh

- Separate user-supplied shared texture archive resolved 590 texture names, including the previously missing original vehicle materials. Complete original DFF atomics found for 32 of 212 vehicle definitions sampled. Converted original monster truck (13 atomics, nine material textures) and reproduced byte-identical DFF/TXD using `tool/import_mobile_actor.py`. Native GameplayFiles loaded it with original handling data, entered it and drove 6.86 metres on real Los Santos terrain. Optional real original pedestrian static bind-pose import added 1,209 triangles to the same native frame. Full car fleet and skeletal animation remain pending.
- Cross-compiled Android native engine from the all-city streaming changes using NDK r28c/API24 for arm64-v8a and x86_64. Created updated debug test APKs by replacing only the native engine library in the previously verified Flutter host APKs and re-signing with a new debug key. Verified all other archive entries unchanged, 16KiB alignment, and v2/v3 signatures. ARM64 APK SHA-256 `bb34601fa48938085fac3f03b7aee12f77b0c93798513828a61e4c8ffbebf4c9`; x86_64 APK SHA-256 `f0a2e16afb0fcd74ff072759a44071c3151b2dfa00a03fdcdb263c76e78a5203`. No assets embedded in either APK. New package runtime/SA-MP test pending; installation over the previous differently signed debug APK may require uninstalling it.

## 2026-12-25 expanded outdoor world and collision streaming

- User-supplied archive import with `--region all`: 7,677 distinct original-model files, 7,720 native model IDs, 30,483 outdoor placements, and 3,606 retained LOD relations. 41 model conversions were skipped (missing textures, unsupported/incomplete mesh bindings or bounded decoder timeout). The full native per-model preview pass verified all 7,720 imported IDs. A one-atomic model with a unique named root and explicitly named Omni light-helper child frames can be converted in a static bind pose; incomplete multi-mesh atomics are still excluded.
- Indexed COL files once and bounded initial/static collision to a local window, rebuilding on movement, spawn, teleport and interior changes while preserving dynamic collision. Compared the user-supplied original map.zon regions: 9,251 Los Santos, 4,869 San Fierro, 7,603 Las Venturas and 8,760 countryside/desert placements. The native GameplayFiles acceptance harness opened the private converted world, spawned and walked 3.5 metres grounded in each of the four regions; original-textured preview produced 19,470–36,344 triangles in the city samples and 35,953 in the countryside sample. No physical device or actual Android performance claim.
- Stable texture qualification and byte-identical texture deduplication prevent repeated copies/unstable GPU-cache names. All 20 native Release CTest suites passed after updating synthetic empty-COL fixtures to use valid headers; native regressions cover collision-window replacement, dynamic collision preservation, teleport/reload, filename parentheses and texture deduplication. No game content is present in the source tree.

## 2026-12-25 RSC1 run-length texture decoding

- Identified an escape-marker block-run layout in the unencrypted user-supplied texture archive. Decoder requires valid bounds, exact BC1/BC3 base or full mip-chain size, rejects ambiguous layouts, and follows only explicit affiliate names while rejecting cycles and conflicting duplicates. 3,318 raw and 6,696 run-length records validated; 2,269 affiliate names resolved, giving 12,272 unique texture names. 146 unsupported record layouts remained. Visually inspected representative decoded material images; no asset content added to Git.
- Synthetic bounds, malformed-run, alias, cycle and truncation tests passed. Expanded private Los Santos import: 1,939 distinct model files, 1,965 model IDs, 6,453 original placements, and 915 retained LOD links. Native preview passed every one of the 1,965 model IDs. A nearby 64-object window produced 23,272 triangles with original textures, and 57 collision placements in the 250m test neighborhood supported 4.98m of grounded walking. This is not a complete map or Android test of the expanded scene.

## 2026-12-25 conservative original-map import

- A model ID being present in the original backup is not sufficient to prove a name match. Cross-checking readable collision headers against backup model definitions produced 23,958 matching embedded placements and 735 conflicting placements. The test importer prefers the unique model name from the same IMG collision header for streaming IPLs; it excludes unverified streaming model IDs and conflicting named text placements. It retains original positions, rotations, available draw distances and remaps LOD references when both objects were imported.
- New reproducible offline sample tool: `tool/import_mobile_world_sample.py`. It uses separately supplied DragonFF, the user-owned model and texture archives and original data directory; only raw BC1/BC3 texture records and compatible single-frame/single-mesh DFFs are included. It never includes or distributes copyrighted assets.
- Ran the tool twice using distinct output directories and compared IMG/IDE/IPL/COL output byte-for-byte. Native world test passed all 438 distinct model IDs (434 unique model files), 1,102 placements, 101 collision placements and 7 metres of grounded walking. Converted sample still has substantial scene holes; complete textures, unsupported geometry, unmatched placements and original animation playback remain pending. This is not an expanded Android test.

## 2026-12-25 user-supplied mobile asset compatibility

- Private asset tests against user-supplied mobile archives: original IMG v2 scanner accepted 13,557 directory records (12,964 DFF, 164 IPL, 216 COL, 149 IFP, 64 DAT). All 164 binary IPL files parsed (36,569 placements) and all 216 COL archives parsed (8,255 records). The separate multiplayer COL archive yielded 1,457 records. No game asset bytes are included in the repository.
- Current DFF parser decoded only 4 of 12,964 directly. External DragonFF (GPLv3, used separately as a private test converter; not embedded in Aura) converted eight single-frame building samples to standard DFF; all eight passed native preview with placeholder textures. For a 101-triangle terrain sample, the original texture archive's two uncompressed BC1 records were repackaged as TXD and both decoded by Aura. No custom RSGD protection was bypassed.
- From real collision IDs, matched 24,693 of 36,569 binary IPL placements. The subsequently supplied standard data backup contained existing DFF names for 36,514 placement IDs (99.85%; ID availability, not independent name validation) and supplied 9,315 text placements. Native host world test on a converted partial Los Santos batch: 58/58 models passed, 317 original placements, 51 collision placements; on-foot movement covered seven metres and stayed grounded. Temporary per-model dictionaries and draw distances supported the partial conversion; not a full world or mobile gameplay test.
- Original text data exposed three parser issues: packed entity flags in the IPL interior field, legal single-field short draw distances, and animated IDE objects needed for static bind-pose placement. After the fixes, 52 of 53 original text IPLs parsed (9,268 placements); one file still references absent model ID 6013. Animated playback remains unimplemented for these objects. No original assets or converted textures are distributed.

## 2026-12-25 live SA-MP Android join (base a79f619)

- Installed the same verified x86_64 debug APK on an official AOSP API 28 emulator using software CPU/GLES emulation. Hosted official open.mp 1.6.7.3218 under QEMU i386/Linux with the real legacy network on 127.0.0.1:27777, announcement disabled. Emulator used its documented 10.0.2.2 host address. No public server or third-party player was involved.
- First join: actual server logged AuraTest player 0 connecting, spawning, then disconnecting at the spawn boundary. Native UI correctly reported missing loaded collision geometry; the original test COL was a placeholder, not a product networking regression.
- Generated a matching original COL2 ground triangle; verified the shipped parser read the exact three vertices. Replaced only the disposable map fixture (no production code or APK modifications). Second join at 04:14 IST: server recorded CONNECT and SPAWN, Android showed Playing, received the server chat, rendered synthetic terrain and displayed the server-sent confirmation dialog. Server had no PART before screenshot/teardown. This verifies actual SA-MP join, spawn and incoming chat/dialog on installed Android, not GTA asset fidelity, physical-device performance or ordinary MTA interoperability.
- Reproduce the original fixture with `python3 tool/make_android_join_fixture.py <directory>` and compile `native/tests/fixtures/samp_android_join.pwn` using official open.mp Pawn compiler. This fixture is original synthetic geometry, not GTA:SA assets.
- Native MTA admission remains unavailable in Aura. The previously verified Linux opt-in MTA companion resource is distinct; its installed-app connection remains blocked by the cloud network restriction on the MTA server updater. No mock connection or screenshot was reported as a real MTA connection.

## 2026-12-25 Android APK and emulator smoke test (base 8eb211e)

- Official Flutter 3.50.4/Dart 3.14.4, Android SDK 36/35, NDK r28c, Gradle 9.5.0 and JDK 21 produced a full x86_64 debug APK locally with `flutter build apk --debug --target-platform android-x64 --no-pub`. APK v2 signature verified; SHA-256 `4c0765075f556c80bc7a72a16e38aae871fb1385d4a2672d572f0e46f81aa36a` (95,753,482 bytes). This is an emulator build, not an ARM64 phone release.
- Also built a signed ARM64 debug APK using `flutter build apk --debug --target-platform android-arm64 --no-pub` (94,942,197 bytes, SHA-256 `b360c961dc5b75032e8ebb84cfe3d2fff1dae2339f8ed38e5ba4262157ba391a`). APK v2 verification passed; ARM64 Flutter runtime and native preview library present; min SDK 24, target SDK 36. Package verification only; no ARM64 device install.
- Official AOSP Android 9/API 28 x86_64 emulator without hardware virtualization: package and activity services booted, ADB install returned Success, Aura MP process started and MainActivity resumed. First launch timed out while Android System UI reported an ANR. A second boot with two virtual cores and 2 GiB RAM displayed the real Flutter launcher (ActivityManager reported +1m25s26ms); screenshot captures the actual launcher behind the system warning. No smooth or interactive gameplay claim. Android 11 software emulation never reached stable package/activity services.
- This run did not complete the installed app’s live MTA companion test: the isolated MTA server attempted an external updater request blocked by the cloud network policy. The previously verified Linux MTA resource/Python/Dart/native tests remain separate. No stock MTA player admission, physical-device performance, or iOS build verified. No paid services, CI runs or main merge.

## 2026-12-25 native companion bridge (base 2c6f2ef)

- Re-ran the real Linux MTA 1.6 loopback server with the opt-in resource. Both Python and Dart two-account movement/chat/cleanup integration tests passed. Optional coordinate-only fixture exported the actual server's two rosters; the C++ platform row decoder and authoritative world adapter accepted them, applied local movement and the second actor. No native MTA player was admitted.
- Flutter 3.50.4/Dart 3.14.4 analyzer clean; **29/29 Flutter tests** passed, including platform-channel sequence rebasing, not-ready retry, no credential transfer, malformed direction and concurrent request refusal.
- Native CMake 3.31.6/GCC 14.2: **20/20 CTest**, **20/20 ASan/UBSan** (LeakSanitizer disabled in sandbox). Tests cover the shared platform row decoder, bounded identities and roster, native gameplay view lifecycle and separate backend gates.
- Android NDK r28c, arm64-v8a API24 Release: linked native GLES/JNI library, verified all three companion JNI symbols and matching javac-generated signatures. Android API 36 Java host and all Android Kotlin launcher sources compiled against the official platform jar and Flutter 3.50.4 engine jar with Kotlin 2.4.20; two pre-existing deprecated AudioTrack warnings. No APK or physical GPU/runtime test.
- iOS platform view registration, Objective-C++ bridge methods and existing Xcode source-phase entries inspected; no macOS/Xcode SDK or Metal device run. No public server, paid services, GitHub Actions, main merge or package build.

## 2026-12-25 MTA companion verification (base 70a09d1)

- Official Linux x64 MTA 1.6 package from [linux.multitheftauto.com](https://linux.multitheftauto.com/); disposable loopback `127.0.0.1:22403/22405`, listing and LAN announcements disabled, only `aura_world` installed. Python `tool/mta_world_live_test.py` and Flutter/Dart `tool/mta_world_dart_live_test.dart` passed against its actual Resource Web Access API with dedicated, non-admin accounts. Server-created peds moved, other clients observed their exact positions, companion chat traversed the server, unauthorized account/replay/invalid movement/rate-limit requests were rejected, and peds were removed on close and timeout. Native player count remained zero.
- Official Flutter 3.50.4/Dart 3.14.4; all 88 locked hosted dependency archives checked against the committed SHA-256 values; `flutter pub get --offline --enforce-lockfile`, `flutter analyze --no-pub` clean and `flutter test --no-pub`: 27/27 passing, including strict response parsing, redirect refusal, rate limit/coalescing, cleanup and widget background handling.
- Native CMake 3.31.6/GCC: 20/20 CTest and 20/20 ASan/UBSan (LeakSanitizer disabled by sandbox limitation). The new companion test verifies authoritative pose, roster bounds and cleanup, no local physics/extrapolation, normalized direction and separation from native SA-MP/MTA transports.
- Android NDK r28c ARM64/API24 Release linked `libaura_gl_preview.so`. The new native adapter interface compiles; Dart-to-native 3D host wiring and physical-device runs are not complete. No APK/IPA, GitHub Actions or paid services.

## 2026-12-24 SA-MP compressed text and end-to-end local server

- Debug CTest: **19/19**; ASan/UBSan: **19/19** (LeakSanitizer disabled because ptrace is restricted in the sandbox). Independent compressed fixture vectors from openmultiplayer/RakNet `64d8ddb` cover empty, short, newline/tab, colour marker and long strings, exact bit counts, truncations and malformed payloads.
- **Live server:** official open.mp `v1.6.7.3218`, x86 binary run under QEMU user-mode on a Linux cloud host with local Debian i386 runtime libraries. Bound to `127.0.0.1:27777`, announce disabled; no external clients connected. Built `native/tests/fixtures/samp_vehicle_live.pwn` with the release's Pawn compiler and ran `samp_live_test 27777 --vehicle-fixture`.
- Verified two native Aura sessions authenticated, spawned, exchanged chat, packet 207 player state and packet 200 vehicle state. Received a split RPC 61 dialog containing exactly 2399 'A' bytes, returned RPC 62 and decoded the server's RPC 93 confirmation. Also verified a global text label and a player-specific text label from the real server. This does not verify the physical mobile HUD or pre-spawn UI.
- Android NDK r28c, arm64-v8a API24 Release: `libaura_gl_preview.so` linked and identified as AArch64 Android 24. iOS Runner compile source entry verified structurally only. No paid services, GitHub Actions, APK/IPA, physical devices or public server testing.

## 2026-12-24 local blocker recovery (base ad63194)

- Native Debug build: CMake 3.31.6/GCC 14.2; **18/18 CTest suites passed**.
- AddressSanitizer + UndefinedBehaviorSanitizer: **18/18 CTest suites passed** with fail-fast settings; LeakSanitizer disabled because sandbox ptrace prevents leak detection. Leak checking itself is unverified.
- Custom MTA wire and security provider tests: 20 consecutive passes each. The fixture checks a Python-generated HMAC-SHA-256 known-answer value, incorrect key, wrong challenge, replay, legacy version, remote endpoint refusal and malformed resource metadata. It is not an official MTA Blue server.
- Android NDK r28c (28.2.13676358), ARM64-v8a, API 24, Release: native GLES/JNI library `libaura_gl_preview.so` cross-compiled and linked; `file` confirmed ELF AArch64 for Android 24. Fixed the C++20 structured-binding capture warning for C++17. This is not a packaged or installed APK.
- iOS Runner: five added file references and source phase entries resolve to existing source files. No Xcode or iPhoneOS SDK available on Linux; not an iOS build.
- No GitHub Actions, Codemagic, paid services, real public game servers, APK/IPA packaging or physical devices used.

- Native Release host CMake build and CTest passed (1 test executable). Fixtures cover case-insensitive lookup, alternate sector fields, malformed records, duplicate names and unsafe entry names.
- The same test passed with GCC warnings-as-errors and UndefinedBehaviorSanitizer. Android NDK Clang produced an AArch64 ELF object and a static library. Runtime execution on Android was not performed.
- Baseline launcher Flutter analysis and five automated tests passed. Android debug APK built and its signature was verified. The [baseline CI run](https://github.com/mmkhyd48-png/Aura-mp/actions/runs/48856511086) built an unsigned iOS IPA and stopped the Android release job at `sdkmanager`.

## RenderWare and previews

Two host CTest suites passed. ASan/UBSan passed the RenderWare fixtures, including nested range overruns, malformed geometry, D3D9 channel conversion, DXT1 transparency, DXT5 alpha, partial-block edges, and the shared preview projection. The ARM64 NDK linker produced `libaura_gl_preview.so`. The Java host compiled against Android API 36 and the JNI export was verified in the library. Metal compilation, EGL runtime, device rendering, and testing with legally obtained game assets are pending. No APK or IPA was rebuilt for this milestone.

## Device preview build checks

Native host tests and iOS ARM64 cross-compilation passed in GitHub Actions. Flutter analysis and all five launcher tests passed locally. The synthetic DFF and TXD ZIP passed native decoding and projection checks. The release APK and unsigned IPA both contain the native preview. No device or legally obtained game-asset rendering test was performed.

## Gameplay acceptance pending

When device builds support a respective subsystem, install the Android ARM64 APK or provisioned IPA(s) on Android, iPhone and iPad. Record device and build version for: launch and engine initialization, world and character rendering, character and vehicle motion, collision, audio and touch. On authorized SA-MP/open.mp and MTA servers, use two devices to check connections, player and vehicle synchronization, resource downloads, custom vehicles/maps/textures, Lua execution, and reconnect. Record install and gameplay results separately for all three device families.

## Collecting device logs

- Android: capture the on-screen error and note the device model, OS and asset filenames. After a crash, run `adb logcat -b crash -d > aura-android-crash.txt`. For a rendering error without a crash, start `adb logcat -v threadtime > aura-android-render.txt`, reproduce the issue, then stop capture with Ctrl+C.
- iPhone or iPad: use **Settings → Privacy & Security → Analytics & Improvements → Analytics Data** and share the matching Runner/Aura MP `.ips` report. For a rendering error without a crash, capture the visible message and reproduction steps.
- Share the earliest error and its nearby lines. Remove credentials, device identifiers and unrelated personal data.

## World foundation checks

- Host CTest and ASan/UBSan passed the synthetic world path. Android ARM64 compiled the native world library and GLES preview.
- Hosted Linux/macOS tests and the iOS ARM64 compile verified the perspective/depth milestone at `a3a3dd2`. Later residency and LOD changes were checked locally. [Build run](https://github.com/mmkhyd48-png/Aura-mp/actions/runs/49113703912)
- Updated mobile packages, on-device rendering, real map assets, and gameplay were not tested.

## iOS source-repair candidate — 2026-12-29

- Fixed the Metal renderer's invalid fog variable, minimap clipping call,
  Objective-C++ diagnostic-string conversion, invalid dialog presentation
  target, drawable resize feedback loop, and unprojected water placeholders.
- Corrected mixer format to 22050 Hz mono; bounded callback scratch and output
  writes. iOS download completion now uses shared lifetime state and main-thread
  delivery, rejects non-HTTP(S), non-2xx, oversized or unexpected-checksum files,
  and avoids token filename collisions.
- Added runtime Metal capability checks and simulator-enabled Xcode project
  configurations. The iOS CMake target includes transport and graphics panel
  sources and AVFoundation/UIKit.
- PASS: `python3 tool/ios_source_audit.py` (37 Runner source memberships,
  framework settings, plist keys and Flutter bridge routes).
- PASS: `native/tests/ios_render_math_test.cpp` standalone GCC C++17 host test
  (rotation, repeated layout, graphics presets, invalid dimensions).
- PASS: `native/tests/graphics_settings_test.cpp` standalone GCC C++17 host
  test; `native/tests/resource_transport_test.cpp` host fixture linked with
  function-section garbage collection for unused GameplaySession methods.
- PASS: `bash -n tool/build_ios_unsigned.sh`; non-macOS invocation returned
  exit 2 with a clear Xcode/iPhoneOS SDK requirement (no IPA fabricated).
- PASS: `git diff --check`.

These tests exercise source consistency and portable logic, **not** the Apple
frameworks, OpenGL/Metal runtime, native iOS resource callbacks or real network
play on iOS. The connected computer was Linux x86_64 only; Xcode, the iOS SDK
and a reachable Mac/iPad were unavailable. No device IPA or simulator result
is claimed. Run the manual unsigned workflow and acceptance sequence in
BUILD_IOS.md on an authorized Mac; sign and test physically afterward.
