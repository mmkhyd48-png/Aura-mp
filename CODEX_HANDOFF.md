# Aura MP — interim Codex handoff

## Real Android SA-MP join (2026-12-25)

The actual installed x86_64 Aura MP APK connected to a private open.mp
1.6.7.3218 server, spawned as AuraTest and received its chat message
and confirmation dialog. The initial join disconnected because the
synthetic collision fixture was empty; a matching parser-verified
COL2 triangle resolved it without production source changes. See
TEST_RESULTS.md and `tool/make_android_join_fixture.py` plus
`native/tests/fixtures/samp_android_join.pwn` for reproduction.
This verifies Android SA-MP admission on a local server, not full GTA
asset visuals, physical device performance, public server compatibility
or native MTA admission. The prior real Linux MTA companion tests
remain valid; mobile MTA resource testing is still unverified.

## Android debug package and emulator smoke test (2026-12-25)

The official Flutter/Android toolchain produced a signed x86_64 debug APK
locally without GitHub Actions, plus a signed ARM64 debug APK for future
physical-device testing (not run on ARM64). The AOSP API 28 emulator installed the x86_64 build,
resumed the launcher activity and rendered the real Flutter home screen.
The system UI ANR and slow software emulation prevent an interactive
gameplay/performance sign-off. The full installed-app MTA companion test
was interrupted by the cloud network policy on the MTA server updater.
Earlier real MTA resource tests remain valid as separately recorded.
Use a hardware-accelerated Android emulator or authorized physical
Android device for next runtime acceptance; iOS has been deferred.
See TEST_RESULTS.md for precise evidence and APK checksum.

## Embedded companion native-view milestone (2026-12-25)

The resource-only sandbox now integrates the native view path end-to-end at
the source boundary: validated Dart HTTP actor snapshots are converted into
bounded platform rows, and the native joystick returns normalized direction.
The optional embedded Android hybrid-composition GLES and iOS UIKit/Metal
views are separate from native MTA and SA-MP login; the app stays usable
with a top-down map if a renderer fails. Android JNI, Java API 36 and
Kotlin 2.4.20 sources compile; 29 Flutter tests, 20 native and 20 sanitizer
tests pass. Actual official MTA 1.6 loopback server rosters also passed the native platform decoder and world adapter; Python and Dart live clients passed. iOS source wiring is uncompiled without Xcode. Next actual
acceptance requires authorized game assets and physical Android/iPad
testing. Stock MTA Blue admission still needs the legitimate compatible
mobile binary/protocol/authentication and integrity providers: do not
substitute the resource or custom fixture for ordinary native MTA.

## Opt-in MTA companion milestone (2026-12-25)

`mta/aura_world` is an independent server-owner-installed HTTP resource.
It creates server-owned ped actors (not native players), accepts bounded
normalized movement in a reserved dimension, returns authoritative
positions and roster, and supports companion-only chat. The existing
`aura_link` metadata resource remains distinct. The Flutter MTA sheet
offers a separate companion screen and strict HTTPS client. The Python
and actual Dart live integration tests passed against the official Linux
MTA 1.6 server with dedicated resource accounts on loopback; native
player count stayed zero. Flutter analyzer and 27 tests pass; native 20
tests, sanitizer 20 tests and NDK ARM64 native library build pass.

`MtaCompanionGameplay` and the `GameplaySession` companion methods are
separate from native MTA and SA-MP. The next integration step is to expose
the validated Dart snapshots (sequence, local ID, fixed dimension,
actor position/heading/model) and joystick direction across Android and
iOS view host APIs, with dedicated companion-only 3D session lifecycle.
Do not fake native MTA login/integrity events for this resource. Official
MTA netcode/security access and physical Android/iOS validation remain
blocked. See [resource setup and tests](mta/README.md) and
[MTA_HANDOFF.md](MTA_HANDOFF.md).

## Verified SA-MP dialog, messages and 3D-label decoding (2026-12-24)

The previous compressed-string blocker is resolved at the source layer. The
BSD RakNet English frequency table exactly matches the release-pinned legacy
implementation, which encodes a compressed **16-bit** bit count; see
[native/third_party/raknet_string/ORIGIN.md](native/third_party/raknet_string/ORIGIN.md).
Aura implements a separately bounded decoder, preserves the true payload bit
length through legacy RPC extraction, and rejects truncation, oversized text
and extra payload storage. It now handles RPC 61/36/58 dialogs and text-label
metadata. Text-label state survives updates and clears at hide/disconnect;
GPU/HUD text presentation remains unimplemented. RPC 93 now reads RGBA then
DynStr32, and player textdraw RPC 83/134/135/105 uses offset 2048.
Dialog replies no longer require a player to have spawned after an established
legacy connection (the live response fixture below occurs after spawn).

Verified fresh local open.mp 1.6.7.3218 (official x86 binary under QEMU user-mode
in this 64-bit Linux cloud host; no public listing, 127.0.0.1 only).
The Pawn fixture and `samp_live_test <port> --vehicle-fixture` verified actual
two-client authentication, spawn, chat, packet 207 movement, packet 200 vehicle
movement, exact reassembly and decoding of a 2399-byte compressed dialog,
dialog reply and server message confirmation, and both label namespaces.
Native Debug and ASan/UBSan 19/19 tests pass (LeakSanitizer unavailable in
sandbox). NDK r28c ARM64/API24 native library links. Main and workflows untouched.
No APK/IPA packaging, physical device, official MTA Blue, or remote game server
was tested.

## Blocker recovery (2026-12-24; base ad63194)

Fresh Linux workspace cloned the latest committed gameplay branch, not the old
unavailable Codex working tree. CMake 3.31.6 restored. The AURA loopback fixture
now uses HMAC-SHA-256 and has explicit version/replay/ack checks, bounded manifest
diagnostics and wrong-key rejection. iOS Runner source membership includes the
new network and HMAC files; no Xcode verification is claimed. This is test-only,
not official MTA Blue native admission. See [BLOCKERS.md](BLOCKERS.md) and
[MTA_HANDOFF.md](MTA_HANDOFF.md) for the remaining authorized provider, real
server and device dependencies. Keep main untouched; no Actions or paid services.

## MTA server connection after `79e8749`

The Flutter launcher opens a live session with the [aura_link server resource](mta/README.md) through MTA Resource Web Access. Credentials stay in memory. The official Linux server v1.6-release-24159 ran the resource on loopback with public listing disabled. The live Flutter test passed directly and through an HTTPS proxy, including the packaged ZIP. Access denial, port mismatch, concurrent sessions, heartbeat expiry, stale request rejection and reconnect were verified.

Flutter analysis was clean, 17/17 Flutter tests passed, both native CTest builds passed 16/16 including ASan/UBSan, and all four OpenSA checks passed. No public server, physical device or mobile build was used. Native gameplay still requires a supported transport and player security providers. Keep web sessions separate from the native admission flow.

## MTA socket transport milestone

`native/include/aura/mta_socket_transport.hpp` and
`native/src/mta_socket_transport.cpp` add a concrete portable connected-UDP
adapter. It resolves IPv4/IPv6 endpoints, uses nonblocking I/O, enforces a
65,507-byte datagram limit and bounded decode-event budget, dispatches callbacks
only from `MtaClientSession::tick()`/the session thread, and handles malformed
datagrams, callback exceptions, peer close and reconnect teardown safely. The
new `MtaTransport::pump()` method defaults to a no-op so existing injected
adapters remain source-compatible. `MtaClientSession::last_error()` now gives
the host a bounded stage diagnostic without exposing credentials or challenge
bytes. `native/tests/mta_socket_transport_test.cpp`
proves a loopback challenge, authentication response, both security decisions,
spawn, movement encoding and clean disconnect with a synthetic wire codec.

The adapter intentionally requires `MtaWireCodec` for packet construction and
decoding. This is the legal boundary for a separately licensed, verified MTA
wire implementation; Aura does not guess the `netc` handshake or bypass login
and anti-cheat. The read-only `samuk190/mta-sa-neon-android` review found an
AGPL-3.0 Neon/San Andreas Online implementation, not proof of classic MTA Blue
interoperability, so no code or binary was imported. Android and iOS runtime
connectivity remain untested and are not claimed.

## MTA session and resource work after `b96dcc2`

The native transport interface now takes a nickname, a security callback and outgoing movement updates. Login and integrity approvals are both required. Denials close the session. After spawn, host tests cover movement on foot and in vehicles, input edges, restart and send failure. Lua 5.4.8 optionally executes a verified startup script in a fresh VM. See [MTA_HANDOFF.md](MTA_HANDOFF.md) for configuration, limits and the updated adapter contract.

Debug and ASan/UBSan passed 16/16 each with Lua enabled, including an instrumented Lua library in the sanitizer build. The Lua-disabled session test and all four OpenSA tests passed. Flutter analysis reported no issues and 13/13 tests passed. The launcher still supports browsing only for MTA. Live joining, actual provider approvals, wire delivery and mobile runtime behavior remain unverified. No APK or IPA was built.

## Multi Theft Auto integration after `55a1660`

The native host can inject an MTA adapter through `GameplaySession::start_mta`. The session verifies staged resources, applies local spawn and remote rosters to the shared world and cleans up on disconnect. See [MTA_HANDOFF.md](MTA_HANDOFF.md) for the event contract and live transport blockers. The launcher remains browser-only for MTA. The fixture-based integration passed both native test builds and the Flutter routing guard passed. No live server or mobile build was used.

## Engine stability pass — 2026-12-16
- Fixed `AudioMixer` engine-voice lifecycle handling. Empty engine clips no longer reach a zero-length modulo operation, changing engine clips reset their cursor, and `clear()` releases the engine reference and cursor.
- Fixed skeletal locomotion crossfades to account for quaternion hemisphere signs before normalized interpolation, avoiding long-path rotations during transitions. The existing synthetic animation fixture and all native suites pass.
- Verified with Kitware CMake 3.31.6, GCC 14.2 and GNU Make. The normal CTest suite passes 13/13, the four OpenSA Makefile tests pass, and an ASan/UBSan CTest build passes 13/13.
- No new platform rendering, Flutter, Android or iOS code was added. Multiplayer connectivity and APK/IPA builds remain deferred.

## Rendering and timestep pass — 2026-12-16
- Water surface generation now rejects non-finite synthetic polygon coordinates and flow values before they reach either renderer.
- Preview lighting factors are clamped to the same normalized range used by the shared scene data, preventing backend-dependent overbright output.
- The openSA vehicle adapter now subdivides host frames at the documented 50 Hz solver tick, reducing suspension and traction differences between 20 ms and longer host updates.
- The normal CTest suite remains 13/13, all four OpenSA Makefile tests pass, and ASan/UBSan CTest remains 13/13. These are host/synthetic checks. GLES/Metal water transparency, fog blending and mobile frame pacing remain unverified without device SDKs and GPU hardware.

## Flutter validation and progress pass — 2026-12-16
- Restored official Flutter 3.50.3 with Dart 3.14.3 under `/workspace/tools/flutter`. `flutter analyze` is clean and all six existing Flutter tests pass.
- Fixed resumable-download progress reporting to clamp values to 0..1 and removed a duplicate completion rename path. This keeps generic loading indicators determinate and prevents false over-100% progress or completion errors from inconsistent length metadata.
- Added a synthetic openSA adapter regression comparing one 100 ms update with five 20 ms updates. The fixed 50 Hz substep path produces equivalent state within the test tolerance.

## Download rollback and fixture coverage — 2026-12-16
- Added Flutter coverage for corrupt ZIP rejection and extraction failure rollback. Both cases leave the game tree clean and clear the active download job.
- Added an OpenSA adapter duration-equivalence regression for irregular host timing. Existing audio lifecycle coverage continues to exercise repeated engine selection, empty clips and clearing.
- Flutter analyzer and all eight Flutter tests pass. Native CTest remains 13/13, all four OpenSA Makefile tests pass, and ASan/UBSan CTest remains 13/13.

## Transfer fixture checkpoint — 2026-12-16
- Rechecked the resumable transfer implementation against the existing synthetic archive, corruption and rollback coverage. No additional source defect was verified.
- A loopback `HttpServer` fixture could not be used from `flutter test`: `TestWidgetsFlutterBinding` deliberately replaces all `HttpClient` traffic with a 400-response fake. A direct override recurses through that fake client. Interrupted HTTP range, invalid Content-Range, cancellation and retry behavior therefore remain unverified until the transfer service has an injectable client or a non-widget Dart test harness.

## Injectable transfer validation — 2026-12-16
- `DownloadService` now accepts an optional `Dio` instance while preserving the default production client and public call sites.
- Deterministic adapter fixtures cover valid Range resume, invalid Content-Range rejection, servers ignoring Range, transient 5xx retry, cancellation cleanup and concurrent service isolation.
- The transfer path now rejects malformed ranges before appending and retries retryable 5xx responses up to two times. Flutter analyzer and all 12 Flutter tests pass. Native CTest remains 13/13, all four OpenSA Makefile tests pass, and ASan/UBSan CTest remains 13/13.

## Environmental water completion — 2026-12-16
- Completed `EnvironmentData::water_height` for sloped synthetic water polygons. Sampling now triangulates 3/4-vertex polygons, performs bounded point-in-triangle checks and interpolates the plane height instead of returning the maximum vertex height from a bounding box.
- Added an OpenSA environment regression covering sloped interpolation and outside-polygon rejection. GPU water animation and platform transparency remain device-unverified.

Branch: `native/gameplay-controller`. Preserve main and the original device-model-preview branch. Review and fix existing work before rewriting. Do not start GitHub Actions or paid services; use local builds and [skip ci] commits.

## Implemented prototypes (not verified by a fresh build)
- Shared C++ gameplay controller, ground collision spatial index, world residency and explicit IDE/IPL/IMG/COL loading.
- Android GLES/JNI and iOS Metal gameplay sessions, Flutter asset selection, shared touch layouts, movement, camera, jump, sprint, crouch and driving controls.
- DFF/TXD static character and vehicle models; skin/HAnim decoding, IFP animation, locomotion selection and transition blending.
- Vehicle pool, entry/exit, chase camera and configurable kinematic handling.
- Renderer texture caching and native regression tests.

## Review first
- Run local CMake configure/build and CTest; Flutter analyze/test; Android and iOS device builds when SDKs are available. No new gameplay build has been verified.
- Check JNI/Java/Kotlin and Objective-C++/Swift signatures, Xcode source membership, PIC and linker dependencies.
- Verify skin/HAnim formats and IFP clip names against lawful fixtures; check static DFF compatibility. Test populated collision index, vehicle geometry and handling. Verify touch overlays and lifecycle resets on devices.
- Ground collision lacks walls; COL loading scans objects repeatedly; only one IMG supported; GPU geometry rebuilt frequently. Vehicle handling is not full rigid-body physics. Reverse, suspension, wheel animation and handbrake remain pending.

## Reuse-first upstream plan
- Candidates: https://github.com/XiaoNiaoa/samp-mobile and https://github.com/kuzia15/SAMP-Mobile for mobile controls, HUD, chat, dialogs, synchronization and networking; https://github.com/gta-android/gta-reversed-android and https://github.com/Almamu/gtasa-android-matching for mobile input; https://github.com/multitheftauto/mtasa-blue for MTA backend.
- No new SA-MP Mobile code has been imported. Upstream license fetch returned 404; root Aura LICENSE fetch also returned 404. Verify actual license, provenance, pinned revision and compatibility before importing. Keep attribution and applicable notices; do not assume public code is licensed for reuse.
- Prefer portable components over Android-specific binary hooks. Preserve Flutter launcher and shared native interfaces. No proprietary assets or client binaries in source control.

## Multiplayer milestone — SA-MP transport foundation
- Added `aura::SampConnection`, a portable POSIX UDP implementation of the RakNet offline handshake used by SA-MP/open.mp. It validates the magic, response IDs and negotiated MTU, exposes explicit disconnected/requesting/connected states, applies a bounded timeout, and closes sockets on every failure path.
- Added a controlled loopback UDP peer in `native/tests/samp_connection_test.cpp`. All five native CTest suites pass locally, including the handshake lifecycle. The Android NDK ARM64 build also compiles and links the transport alongside the existing GLES preview.
- This first transport milestone did not claim SA-MP login, RPC decoding, player or vehicle synchronization, chat, dialogs, custom models, or production-server compatibility. The connected-session milestone below now covers tested fixture paths for login and RPC decoding.

## Connected session milestone
- Added `SampSessionCodec` for bounded connected RakNet frames, sequence de-duplication, reliable RPC envelopes, ACK/NACK classification and MTU checks. Added `SampClientSession` to send the SA-MP login RPC payload after the offline handshake and poll decoded events.
- Added controlled local-server coverage for handshake, login transmission, RPC decoding and a synthetic player-spawn event. Remote spawn state can be applied through `GameplaySession::apply_remote_player` and is rendered with the existing character mesh when one is loaded.
- All five native CTest suites pass, and the Android NDK ARM64 GLES target still compiles and links. The test login and spawn body are controlled fixtures. A real SA-MP/open.mp server has not been connected, so authentication, revision-specific RPC layouts and live synchronization remain unverified.

## Protocol compatibility milestone
- Audited open.mp revision `2b4a69dd606dc2f93e98b0f1ffe8801cc01633f5` under its MPL-2.0 license. Its `Shared/NetCode/core.hpp` confirms RPC 25 `PlayerConnect`, RPC 32 `PlayerStreamIn`, RPC 93 `SendClientMessage`, and RPC 138 `PlayerQuit` field layouts. No upstream source was copied into Aura MP.
- Corrected the login payload to include the version and key strings. Corrected player-stream decoding for team, skin, optional 0.3DL custom skin, position, angle, colour, fighting style and skill fields. Added chat, quit and RakNet single-record ACK/NACK decoding and ACK encoding.
- Exposed the shared session through `GameplaySession` and Android JNI/Java methods for connect, poll and disconnect. Remote player stream events now enter the existing world state. iOS can use the same shared C++ API, but no Apple SDK is available here for an Objective-C++ runtime build.
- Host CTest remains five-for-five, and the Android ARM64 native target compiles and links. No controlled real open.mp server is available in this environment. Authentication, real server spawning, retransmission timing and live movement synchronization therefore remain unverified.

## Reliable session milestone
- Added a bounded pending-send queue for login and chat RPCs. ACK records remove acknowledged packets, NACK records are classified, and packets are retransmitted after a configurable interval with a maximum attempt count. Incoming reliable RPCs are acknowledged automatically.
- Added verified outgoing chat using open.mp RPC 101 `PlayerRequestChatMessage`. The controlled UDP server test now checks login, server spawn, client ACK, outgoing chat and server ACK. All five native CTest suites pass, and the Android ARM64 native target compiles and links.
- The Flutter server selector still launches a compatible installed mobile client through the existing `LaunchService`. Native session methods are available to Android gameplay hosts, while a full Flutter-to-native live session requires a gameplay screen with local map assets and is not claimed complete.
- open.mp `PlayerFootSync` packet 207 uses bit-packed compressed vectors, quaternions and optional fields. Outgoing local movement remains pending until those helpers are ported or reused from a compatible licensed implementation. No real open.mp server or physical device was available for live verification.

## Remaining major milestones
- Actual playable world, collision and vehicle physics, mobile HUD/minimap, customization and asset discovery.
- SA-MP 0.3.7/0.3DL/open.mp networking, RPCs, synchronization, dialogs, textdraws and custom models; separate MTA backend, resources and Lua support.
- VAC only via genuine authorized integration; no spoofing or bypass. Keep optional and independent of ordinary servers.

This is an interim handoff, not a release or claim of multiplayer compatibility.

## Resource downloader and APK continuation
- Integrated origin commit `3eef63c` by fast-forward before changes. The launcher now supports resumable HTTPS package downloads: remote package archives live in `Aura MP/.downloads`, use HTTP Range when a partial file exists, restart safely when Range is ignored, and retain partial data after cancellation or transport failure.
- Added completion-length validation before extraction and preserved SHA-256 verification. Added `repairInstalled()` for previously installed, checksum-pinned game-resource packages; it runs after first-launch storage/manifest initialization and never auto-downloads a new untrusted resource. First-launch setup still requires an explicit download or user folder import.
- Regression status: Flutter analyze clean, all 6 Flutter tests pass, and all 10 runnable native test executables pass (the authorized live-server fixture remains invocation-only without a port). Rebuilt ARM64 debug APK at `build/app/outputs/flutter-apk/app-arm64-v8a-debug.apk` (SHA-256 `873dee12578a343829ba4c1fce81d8fb6a4953df86bb35aefe2ad3520381a1ae`).

## Engine reuse decision
- Re-reviewed `openSA`, `librw`, `gta-reversed-android`, `gta-reversed`, `gtasa-android-matching` and `sa_modern` before further engine work. No candidate is a complete reusable Android+iOS ARM64 runtime.
- `openSA` remains the preferred MIT source for separable world-data and gameplay components. `librw` remains the preferred MIT codec/library candidate. Neither replaces the native game runtime.
- `gta-reversed-android` is the closest Android runtime, but it is tied to an original Android game build and Android-specific integration. `gta-reversed` and `sa_modern` are desktop projects. `gtasa-android-matching` is executable-matching infrastructure. None supplies the requested shared mobile runtime.
- No new engine code was duplicated or imported in this review. The exact blocker and licensing/provenance boundary are recorded in [LICENSE_AUDIT.md](LICENSE_AUDIT.md).

## openSA component integration
- Reused the pinned MIT openSA `Handling` and `VehiclePhysics` sources under `native/third_party/opensa`. The implementation remains isolated in `aura_opensa_physics` and preserves Aura's existing vehicle controller while its adapter boundary is validated.
- Added a focused rigid-body regression with synthetic handling and flat-ground data. It verifies forward acceleration, wheel contact and braking using the upstream implementation. All six native CTest suites pass.
- This is source reuse of an implemented upstream vehicle subsystem, not a claim that the full openSA runtime is mobile-ready. Weather, water, population, audio and full streaming remain candidates for the same provenance-checked component approach.

## openSA vehicle runtime adapter
- Aura `VehicleState` now accepts an optional upstream `HandlingData` profile and initializes a retained `vp::CarPhysics` instance on first controlled update. Existing mobile throttle, brake and steering values map into openSA gas, brake and steering inputs. Position, heading and forward speed are copied back into Aura state, while wheel contact and suspension remain owned by the upstream model.
- The adapter is opt-in, so existing vehicles and multiplayer state interfaces remain source-compatible. `aura_world` links the MIT physics target for the gameplay runtime.
- The focused adapter test initializes the upstream model through `aura::step_vehicle`, while the upstream regression still covers acceleration, wheel contact and braking. All six native CTest suites pass. Android ARM64 native linkage also passes.
- Handling-data loading is available through the imported `HandlingCfg` parser, but no automatic vehicle-model-to-handling lookup has been introduced yet. Environmental imports remain deferred until this adapter is exercised with lawful handling data.
- Imported openSA MIT `Timecyc` and `WaterDat` parsers as `aura_opensa_environment`, with a bounded synthetic test for weather-key sampling and water polygons. This is the first environmental reuse slice and remains data-only until the renderer consumes user-provided files.
- Added `EnvironmentData` to connect openSA timecyc samples to preview lighting and water polygons to bounded surface-height queries. `GameplayFiles` and `GameplaySession` accept optional user-provided `timecyc.dat` and `water.dat` paths, and `WorldWindow` applies the sampled ambient/directional lighting to scene batches. No game files are bundled.
- The seven native CTest suites pass after the runtime wiring, and Android ARM64 native linkage passes. Full sky gradients, animated water waves, automatic handling.cfg discovery and multi-IMG archive discovery remain next integration tasks.

## Game-data discovery milestone
- Added bounded recursive game-directory discovery for IDE, IPL, COL, multiple IMG, `timecyc.dat`, `water.dat` and `handling.cfg` files. `GameplayFiles::discover` now opens up to 16 IMG archives and keeps their streams and indexes alive for the existing multi-source `WorldWindow` lookup.
- Vehicle loading now reads discovered `handling.cfg`, matches the DFF stem against upstream `HandlingCfg`, and enables the imported openSA physics profile automatically when a valid row exists.
- Added an eight-test native regression including multi-IMG discovery. Android ARM64 native linkage still passes. Automatic selection of the correct stock IDE/IPL section among large installations and collision broad-phase optimization remain follow-up work.

## Updated upstream investigation
- Almamu/gtasa-android-matching reports fully matching tracked Android code; investigate platform abstraction and licensing/provenance before selecting it as an engine backend. Do not assume iOS support or redistribution rights.
- kuzia15/SAMP-Mobile GTA-2.11 revision 0a805d4c3d1adbc0baccd02125901f9987cb1ab1: TouchInterface uses libGTASA hooks; inspected camera and adjustable-button implementation files are effectively empty. Project-wide reuse license not established.
- MIT gta-android/gta-reversed-android: inspected TouchInterface.cpp and iOS joystick implementation files returned empty content.
- No upstream control source imported yet. Preserve existing gameplay branch until a viable licensed backend is verified.

## Cross-platform backend evaluation
- Related candidate: https://github.com/Almamu/sa_modern (desktop ports including ARM64 Linux and macOS build targets). Evaluate SDL input, platform abstraction and renderer boundaries before any integration. macOS does not establish iOS compatibility.
- Acceptance gate: verify rights and dependency licenses, build locally without CI, run lawful user-provided assets, demonstrate touch movement and lifecycle on Android and iOS, then integrate multiplayer adapters. Keep existing launcher and experimental backend until these gates pass.

## Game-directory host wiring
- Added `GameplaySession(game_dir, ...)` and a `GameplayFiles(GameAssetPaths, ...)` constructor so one discovered directory feeds IDE/IPL, all IMG archives, COL, environment and handling data through the existing runtime.
- Android now exposes `GameplayNative.fromGameDirectory(...)` and `GameplayActivity` accepts a `gameDir` intent extra. iOS `ModelPreview` exposes `play(gameDirectory:x:y:z:interior:completion:)`, both reusing the same shared C++ session rather than duplicating discovery logic.
- These host entry points are source-integrated but not device-tested here: this workspace currently has no Android SDK/CMake executable and no macOS/Xcode toolchain. Existing native test/build results from `c14bfd9` remain the last verified baseline.

## Build environment verification
- Rechecked the workspace after `50f2e8a`: `/usr/bin/c++` is available (Debian GCC 14.2), but `cmake`, `ninja`, Flutter, Android SDK/NDK and `adb` are not on PATH. Java is available.
- The preserved `/tmp/aura-discover-build` generated tree was incrementally rebuilt with `make`; all eight native test executables completed successfully: asset discovery, control layout, gameplay, IMG archive, openSA environment, openSA physics, RenderWare and SA-MP connection.
- `ctest` is also unavailable, so tests were invoked directly. No new AudioBank, RadioStream, PathNodes or PopCycle integration was added because there is no project generator/toolchain available to configure and verify those changes safely. Android/iOS host builds remain unverified.

## Portable continuation checkpoint
- Re-ran the preserved Make-generated tree with GCC 14.2 and all eight native test executables passed again.
- The available checkout contains only the already-vendored openSA data/physics/environment slices; AudioBank, RadioStream, PathNodes and PopCycle remain outside the repository screening cache and are not yet integrated into Aura's runtime. Importing them now would require adding and wiring new sources without CMake regeneration, so no untested code was accumulated.
- Next safe milestone after CMake is restored: vendor the MIT PathNodes/PopCycle sources first, add bounded runtime loaders and focused fixtures, then integrate AudioBank/RadioStream behind an audio capability boundary.

## Path and population integration
- Retrieved `PathNodes.h/.cpp` and `PopCycle.h/.cpp` from the pinned MIT openSA revision `4ec5242c8cbdb628566ea6459d2658b4b40c0d3f`, preserving attribution in `native/third_party/opensa/ORIGIN.md`.
- Added both sources to `aura_world`, added `opensa_population_test`, and added `native/Makefile` as a reproducible GCC/Make path independent of CMake regeneration.
- The new focused test passes with GCC 14.2 and the existing eight native test executables still pass. AudioBank/RadioStream remain next; they require an audio decode boundary and will not be imported without a similarly verifiable dependency path.

## Audio source integration
- Retrieved pinned MIT openSA `AudioBank` and `RadioStream`, plus the retained public-domain `stb_vorbis.c` decoder. The decoder is compiled once through `RadioStream.cpp` (not as a second translation unit, avoiding duplicate symbols).
- Added `aura_opensa_audio` to CMake, portable Make targets, and `opensa_audio_test` for bounded missing-data/decoder initialization behavior. The new audio test and the existing eight native tests pass.
- `GameplaySession` now exposes `load_audio(directory)` and `open_radio_track(index)`. This is a portable loading/decoding boundary only; Android/iOS audio output adapters remain host-specific and unverified without their SDKs.

## Population runtime boundary
- `GameplayWorld` now owns optional openSA `PathData` and `PopCycle` services. `GameplaySession::load_population()` loads validated path areas and population schedules, while `traffic_node_count()` and `choose_traffic_group()` expose deterministic inputs for future pedestrian/vehicle agents without inventing movement or packet behavior.
- The existing SA-MP session continues to use the verified RPC decoders; no unsupported movement packet layout was added. Remote-player spawn/removal handling remains intact.
- GCC syntax checking of `GameplaySession`, the two new Make targets, and both focused tests pass. The eight preserved `/tmp/aura-discover-build` tests remain unchanged and passing. Full traffic rendering, wall/vehicle broad-phase collision and live-server movement synchronization remain unverified.

## Multiplayer movement checkpoint
- Retrieved the authoritative open.mp `NetCode::Packet::PlayerFootSync` definition from the current MIT open.mp source. It confirms packet 207 is bit-packed: optional LeftRight/UpDown, keys, position, GTA quaternion, compressed health/armour, weapon/action, compressed velocity, optional surfing data, and optional animation fields. No guessed fixed-layout encoder was added.
- Improved `GameplayWorld` remote-player state to retain target snapshots and interpolate position/yaw during `update()`. Existing spawn and quit handling now produces smooth render state while preserving the verified RPC boundary.
- The shared C++ header passes GCC syntax checking. Live packet encoding/decoding, native server connection from Flutter, and physical-device verification remain blocked on a compatible client bitstream implementation and unavailable mobile SDKs.

## Packet 207 and gameplay movement

- Inspected the licensing checkpoint in `2248082`. The open.mp network bitstream carries RakNet-derived license terms. Aura now uses its own packet-specific C++ codec and the existing session transport. No upstream implementation, headers, or binary dependencies were imported. The wire layouts were checked against [open.mp PlayerFootSync](https://github.com/openmultiplayer/open.mp/blob/2b4a69dd606dc2f93e98b0f1ffe8801cc01633f5/Shared/NetCode/core.hpp) and its [pinned network dependency](https://github.com/openmultiplayer/open.mp-network/tree/dc3eac9d5dc30f96edcf4e7e64f33d8c241d49ff). The [pinned SDK build](https://github.com/openmultiplayer/open.mp-sdk/blob/08cc69a32d96c0eb8fe063d26c78259e54ca853f/CMakeLists.txt) confirms scalar-first client quaternions.
- Outgoing packet 207 uses the fixed 69-byte client layout. Incoming broadcasts use the player ID, bit-packed optional axes, compressed quaternion, vitals and velocity, plus optional surfing and animation fields. The decoder validates lengths and floating-point ranges before applying a snapshot.
- Connected gameplay ticks send an on-foot position, facing, velocity and input snapshot at up to about 30 Hz through the existing host session. Incoming movement updates streamed-in players through world interpolation, including yaw wraparound. Stream-out, quit and disconnect clear remote characters. Mobile native build targets include the codec.
- A fresh GCC 14.2 Debug build passed all 10 CTest suites. Packet fixtures cover both wire directions, optional fields, truncation and duplicate broadcasts via UDP loopback. The gameplay test covers interpolation and removal. Android NDK and Apple SDK device builds and live SA-MP/open.mp sessions remain unverified.
- The existing transport and login path has controlled loopback coverage. A production session still needs live transport and authentication verification, local spawn handling, and Flutter launcher integration. Outgoing vitals currently use defaults, and gameplay leaves weapon, surfing and animation fields at their defaults. Vehicle sync is a separate packet path.

## Flutter launcher and mobile session

- The SA-MP Connect action now sends the selected host, port, nickname and app-owned game directory to the Android GLES or iOS Metal gameplay host. The launcher checks the imported directory through native discovery and offers the existing folder importer when needed. The existing touch layout, controls and settings are reused.
- Discovery skips modloader content, prefers a colocated IDE/IPL pair with matching names, and reuses the IMG and loose COL loaders. This still loads one map section, up to 16 IMG archives and 32 loose COL files. A server spawn requires walkable collision in that section. The multiplayer view tries the local `male01` pedestrian asset when the imported archives contain it.
- Both native hosts show connection state and chat and provide disconnect and reconnect controls. The shared session runs the initial connection on a worker owned independently of the view, requests class 0 and spawn after login, and starts packet 207 updates after a confirmed spawn in loaded collision. Chat and movement continue through the existing codec. The protocol layouts for the class and spawn exchange were checked against [open.mp class NetCode](https://github.com/openmultiplayer/open.mp/blob/2b4a69dd606dc2f93e98b0f1ffe8801cc01633f5/Shared/NetCode/class.hpp).
- Passed all 10 native CTest suites and all 6 Flutter tests on Flutter 3.50.3. Flutter analyze passed. UDP loopback covers two complete login, class, spawn, chat, movement and disconnect cycles and a failed reconnect. The gameplay regression covers snapping a server spawn to loaded collision and refusing an uncovered spawn.
- **Baseline before the legacy transport change.** Ran official open.mp 1.6.7.3218 bound to `127.0.0.1:27777` with public listing disabled. It answered the server-browser query, but did not respond to Aura's initial `0x05` MTU request. The client therefore never reached login, class selection, spawning, chat or movement on open.mp. A license-compatible legacy handshake and connected transport are needed to advance live compatibility. The loopback fixtures exercise Aura's existing transport envelope.
- The Android JNI source passed a host syntax check with OpenJDK 21 headers. The debug APK build stopped because the Android SDK platform and NDK were unavailable. An iOS IPA and device testing require macOS, Xcode and the iOS SDK.

## Live legacy transport

- The open.mp socket routes browser queries beginning with `SAMP` through a separate handler. Game datagrams go through the SA-MP byte mapping and checksum before the server accepts the three-byte RakNet 2.52 open request. Aura previously sent the padded RakNet protocol-10 `0x05` MTU probe. The legacy exchange uses request `0x18`, cookie `0x1a`, and reply `0x19`. It carries no version byte or negotiated MTU. Aura uses a conservative 576-byte budget. This was checked against the [release-pinned RakNet server](https://github.com/openmultiplayer/RakNet/tree/64d8ddb14d3341436217a9a8815b9511016bb2fa) and its [client-capable successor](https://github.com/openmultiplayer/RakNet/tree/b4d5d68169f235ea9ac69181ad5b57f7140dcfbb).
- The mobile hosts use the legacy path by default. Aura's C++ implementation handles the cookie, reliable connection request, SHA-1 challenge response, acceptance token, and acknowledged connection confirmation. Login uses SA-MP version 4057 with the server token XORed with that version. The session sends legacy RPC and packet 207 frames and reads acknowledgements and movement broadcasts. The former transport envelope is selected explicitly by the existing synthetic test. No upstream RakNet implementation or headers were imported. The login token and serial field were checked against the [open.mp legacy network component](https://github.com/openmultiplayer/open.mp/blob/3d20f3dc0e26917264cdc8585c65913e080a143c/Server/Components/LegacyNetwork/legacy_network_impl.cpp).
- Ran official open.mp 1.6.7.3218 on `127.0.0.1:27777` with announcing disabled. The opt-in `samp_live_test 27777` verified two native clients authenticated, logged in and spawned on the stock GunGame mode. A chat message and a packet 207 position update relayed through the server to the other client. The test exercises native sessions without game assets or a mobile renderer. Wider server compatibility, fragmented payload reassembly and ordered delivery under loss remain unverified. That build skipped split payloads.
- All 10 CTest suites and 6 Flutter tests passed. Flutter analysis and the native network UBSan check passed. Google’s official `sdkmanager` listed API 36, build-tools 36, NDK 28.2.13676358, CMake 3.22.1 and platform-tools. It skipped installation because its SDK license prompts require acceptance. No APK or mobile device verification was produced.

## Android toolchain, RakNet resilience, and driver sync

- After approval of Google’s `android-sdk-license`, installed API 36, Build-Tools 36.0.0, Platform-Tools 37.0.3, NDK 28.2.13676358, and CMake 3.22.1 with the official SDK Manager. The workspace also used Flutter 3.50.3 and OpenJDK 21.
- The legacy receiver now reassembles bounded split payloads before delivery, retains out-of-order reliable ordered messages by channel, filters duplicates and stale sequenced messages, and limits failed retransmission attempts. Outgoing gameplay packets remain small enough to fit one datagram.
- SA-MP driver packet 200 now sends the fixed client layout and decodes the compressed server broadcast. The native session sends driver enter and exit RPCs, tracks streamed vehicle IDs and health, and applies remote vehicle transforms. Gameplay reuses local `vehicles.ide` definitions and existing IMG model and texture readers where those assets are available. The Android gameplay host exposes the existing Enter / Exit control in multiplayer. This covers drivers. Passenger, trailer physics, and unoccupied vehicle sync remain pending. [Pinned open.mp vehicle packet definitions](https://github.com/openmultiplayer/open.mp/blob/3d20f3dc0e26917264cdc8585c65913e080a143c/Shared/NetCode/vehicle.hpp)
- All 10 native regression suites and 6 Flutter tests passed, and Flutter analysis passed. The Android NDK compiled and linked the ARM64 JNI and GLES target. Stock GunGame passed the live login, spawn, chat and on-foot regression. The opt-in vehicle fixture passed live packet 200 relay and reassembly of a server dialog split into multiple datagrams. Compile `native/tests/fixtures/samp_vehicle_live.pwn` with the open.mp Pawn compiler, run it as the gamemode on a local server, then run `samp_live_test <port> --vehicle-fixture`.

## Android build recovery

- Fast-forwarded the branch to `5682aa0` and reapplied the interrupted Android and vehicle changes from a retained local stash. Resolved the overlapping fragment receivers into one path that keeps the upstream 256-part and 256 KiB limits, reorders reliable messages by channel, and ACKs retained fragments and duplicates. The upstream regression cases now exercise that receiver alongside the existing loss and vehicle cases.
- Reused the previously installed SDK, NDK, JDK, Gradle, and Flutter dependencies. Gradle also installed SDK Platform 35 for a Flutter plugin using the existing Android SDK license. The debug build excludes Flutter's optional Vulkan validation layer to reduce packaging size. The native gameplay renderer continues to use GLES.
- Built the signed ARM64 debug APK with `flutter build apk --debug --target-platform android-arm64 --split-per-abi --no-pub`. The split is required to keep native libraries for other ABIs out of the package. The artifact is `Aura-MP-arm64-debug.apk` (86,712,576 bytes, SHA-256 `9e56c48bcafe257714510c9f8d4ddd311347d1a4c7063f393e8209fcaf0fec1e`). Verified APK Signature Scheme v2 with the Android debug certificate, 16 KiB native alignment, an ARM64-only library set, the JNI export, and the merged manifest's non-exported gameplay activity.
- The integrated tree passed all 10 native CTest suites, including the updated fragmentation cases, and all 6 Flutter tests. Flutter analysis reported no issues. APK checks were performed on the build host. Device installation and gameplay remain unverified.

## Integrated resource setup checkpoint
- Reused existing ZIP download, SHA-256, extraction, rollback and progress service. Manifest packages can opt into `gameResources: true`; these require HTTPS, SHA-256, positive size and the game root target. Missing native game data now offers a confirmed download of configured resource packages or manual import, followed by the existing native readiness check. No proprietary resources or download URLs added. The bundled manifest intentionally contains no game resource package.
- Connector-only source change; Flutter analysis, widget tests and APK rebuild pending. Resume across cancellation, repair by individual file hash, first-launch setup and an authorized distribution endpoint remain pending.

## Reproducible Android build recovery
- Verified the integrated environment after fast-forwarding to `f1e7a2a`: Flutter SDK `/tmp/aura-flutter`, OpenJDK 21 `/tmp/aura-java21`, Android SDK `/tmp/aura-android-sdk`, CMake `/tmp/aura-cmake`, API 35/36, Build-Tools 36.0.0, NDK 28.2.13676358 and platform-tools are available. Existing SDK licenses were already accepted; no new approval was required.
- Recovery commands: `curl -L <official Flutter SDK archive> | tar -xz -C /tmp`, `sdkmanager --sdk_root=/tmp/aura-android-sdk "platform-tools" "platforms;android-36" "build-tools;36.0.0" "ndk;28.2.13676358" "cmake;3.22.1"`, then `export PATH=/tmp/aura-flutter/bin:/tmp/aura-android-sdk/platform-tools:/tmp/aura-android-sdk/cmdline-tools/latest/bin:$PATH`, `export ANDROID_SDK_ROOT=/tmp/aura-android-sdk`, `export JAVA_HOME=/tmp/aura-java21`, and `flutter build apk --debug --target-platform android-arm64 --split-per-abi --no-pub`.
- Native suites 10/10, Flutter analyze clean, Flutter tests 6/6. ARM64 debug APK SHA-256: `ec4bbb7ab2e0f5ee60b400ab7bc78c6d5320200dfc55a7a539a26f9bd375994e`.

## Playability audit after e7ad0bf
- Audited the current native session and host surfaces against the pinned open.mp NetCode definitions. Driver packet 200, on-foot packet 207, legacy split reassembly, RPC ACK/retry, streamed vehicle transforms, chat, reconnect and default mobile controls are implemented. The existing live fixture covers login, spawn, chat, on-foot relay, vehicle relay and fragmented RPC delivery.
- Confirmed remaining functional gaps rather than adding guessed wire layouts: passenger synchronization (seat-aware packet 211/vehicle passenger state), server dialog UI and response RPCs, textdraw creation/update/rendering, 0.3DL custom-model download/registration, complete world sector streaming/collision broad phase, remote animation state, and Android/iOS audio output for streamed URLs. The current `rpc 61` fixture only proves bounded transport reassembly; it is not a dialog renderer.
- The open.mp source audit also shows additional sync packets (aim, bullet, weapons, spectator and markers) not yet represented by Aura. Implementing these requires packet-specific bit layouts and host presentation tests; no speculative compatibility code was imported.
- Revalidated the baseline: all 10 runnable native suites pass, Flutter analyze is clean, all 6 Flutter tests pass, and the ARM64 split debug APK rebuild succeeds (`build/app/outputs/flutter-apk/app-arm64-v8a-debug.apk`, SHA-256 `873dee12578a343829ba4c1fce81d8fb6a4953df86bb35aefe2ad3520381a1ae`). No device or iOS SDK is available for runtime verification.

## Passenger synchronization milestone
- Implemented the authoritative open.mp `Packet::PlayerPassengerSync` packet 211 from the pinned MIT source. Aura now validates the exact 27-byte layout (player/vehicle IDs, drive-by/seat/weapon word, compressed health/armour, key words and position), rejects truncation/out-of-range coordinates, routes it through the legacy receiver and applies the passenger's vehicle association and interpolated position to the shared world.
- Added a regression fixture for packet 211 plus malformed-length coverage. All 10 native suites pass, Flutter analyze is clean, all 6 Flutter tests pass, and the ARM64 debug APK rebuild succeeds with SHA-256 `f0a9c93153743128e223fa8e21efd30d34d8990ba4b43117d47d1a1658360b64`.
- Passenger seat rendering and local passenger entry/exit still require a seat-aware vehicle presentation layer; dialog/textdraw UI, custom-model registration, remote animation state and host audio output remain separate milestones.

## Dialog protocol milestone
- Added authoritative open.mp RPC 61 `ShowDialog` decoding with bounded ID/style/title/buttons/body fields, preserving UTF-8 and tabular body text. Added RPC 62 `DialogResponse` encoding with response button, list item and bounded input text, plus `SampClientSession`/`GameplaySession` queue and send APIs for native Android/iOS hosts.
- Added native fixtures covering message-box/input/list-compatible payloads and response wire bytes. This completes the transport-facing dialog milestone; host presentation still needs to consume `take_samp_dialog()` and render password/list controls before device UI is claimed complete.
- Native suites remain 10/10 passing. Flutter analyze/tests and the next ARM64 APK rebuild are pending after this protocol change.

## Native dialog UI milestone
- Connected `GameplaySession` dialog queues and RPC 62 responses to Android JNI/Java and the iOS Metal host. Android now presents message boxes, input, password, list and tabular-list styles with keyboard input, selection, positive/negative buttons and bounded UTF-8 response text. iOS presents native alerts with secure password fields and response callbacks; both reuse the existing GTA mobile control surface.
- Native regression suites pass 10/10, Flutter analyze is clean, and the signed ARM64 debug APK rebuild succeeds at `build/app/outputs/flutter-apk/app-arm64-v8a-debug.apk` with SHA-256 `94cb3029f55fdf73bf89c12073722a1930cae29170234d99fb800bd09c934de8`.
- Textdraw rendering/selection, passenger seat presentation and local passenger sync, 0.3DL model registration, remote animation application and platform audio output remain the next implementation slices; no unverified wire layouts were added.

## Textdraw protocol milestone
- Added authoritative open.mp RPC 134/135/105 decoding for global and player textdraws: pool-aware IDs, box/alignment/proportional flags, letter/text sizing, ABGR colours, shadow/outline, style/selectability, position, preview model/rotation/zoom, secondary colours and bounded UTF-8 strings. Updates are queued through `GameplaySession::take_samp_textdraw()` for the Android/iOS presentation layer.
- Native transport, world and gameplay regression suites remain 10/10 passing; Flutter analyze and all 6 Flutter tests pass. Rebuilt signed ARM64 debug APK SHA-256: `cbc51a48c8371105196a48a4390f8e1255f8057360fa90b1bf21427ea140ab77`.
- The shared engine now has explicit protocol presentation queues for dialogs and textdraws, easing a future MTA adapter. Full GPU textdraw composition/touch hit-testing, 0.3DL model downloads, seat-aware passenger animation, remote animation application and platform audio output remain unverified on physical devices.

## Textdraw selection and MTA boundary
- Added verified RPC 83 textdraw selection sending with global/player pool ID mapping through `SampClientSession` and `GameplaySession::select_samp_textdraw()`. This is ready for a host hit-test callback without changing the shared mobile control layer.
- The official `multitheftauto/mtasa-blue` source was selected as the primary reference, but its large checkout disconnected in this environment before a license/protocol slice could be pinned. No MTA wire implementation was guessed or copied. The existing server-query layer remains separate; a future `MtaSession` should share `GameplaySession` world/resource/audio interfaces while keeping MTA authentication and resource protocol isolated.
- Full native (10/10), Flutter (6/6) and analyze checks pass. Rebuilt ARM64 debug APK SHA-256: `e6bf7d084a5ed14f117b74981538834e0373ec73f5517a17835268fe92c47db7`.

## MTA integration dependency checkpoint
- Retrieved the official `multitheftauto/mtasa-blue` repository with `--filter=blob:none --depth 1` and sparse paths at pinned HEAD `dbd06997a90738adfbfc035be1cc88a012e17fce`. The checkout confirms GPL-3.0 licensing in `LICENSE`.
- Reviewed the isolated client networking and resource interfaces (`Client/sdk/net/CNet.h`, `Client/sdk/net/net_common.h`, `Client/mods/deathmatch/logic/CNetAPI.cpp`, `CResourceFileDownloadManager.cpp`, `CResourceManager.cpp`). They depend on MTA's RakNet-derived `NetBitStream`, packet enums, authentication/session implementation and desktop client framework; these are not license-compatible drop-in Aura components and were not copied.
- Aura's MTA path remains intentionally separate from SA-MP: the existing Flutter MTA server browser/query path is preserved, and the shared world/resource/audio interfaces are the adapter boundary for a future independently implemented backend. A working authenticated MTA session cannot be claimed without a clean-room protocol implementation or compatible licensed dependency; no packet layout or anti-cheat bypass was guessed.

## Remote animation application
- Remote packet 207 snapshots now retain animation ID/flags in `GameplayWorld::RemotePlayer`. The shared animated renderer selects an airborne or walking clip for remote snapshots when the verified animation flags indicate it, while preserving idle fallback for servers that omit animation data. This is deliberately data-driven and does not invent SA-MP animation IDs.
- Native regression suites remain 10/10 passing. MTA Blue remains GPL-3.0 and no Aura license change was made or approved.
- ARM64 debug APK rebuilt after this native gameplay change: SHA-256 `4c368e8aa3aec3ea935046757412c5267ce3410b758cee9c505d268788e1f7cd`.

## Shared audio output boundary
- Exposed the existing openSA `RadioStream` decoder through `GameplaySession::read_radio_frames`, channel/rate queries and Android JNI/Java APIs. Android hosts can now load user-provided audio data and pull bounded interleaved PCM frames for an `AudioTrack` output without duplicating decoding or bundling proprietary assets. iOS can use the same shared frame API from its AVAudioEngine bridge.
- Native suites remain 10/10, Flutter analyze/tests pass, and the ARM64 debug APK rebuild succeeds with SHA-256 `da87d2e8c59f574d1b9eaf18a19e0cf5be4b2a9530d5d0c9ad2a9a8284ed2bd6`.
- Physical-device audio routing, full GPU textdraw composition, passenger seat presentation, 0.3DL registration and advanced streaming/collision tuning remain unverified; the shared engine boundaries are now explicit for future host integration.

## Android radio playback milestone
- Connected Android `AudioTrack` to the existing openSA decoder: `GameplayActivity` loads user-provided audio, opens the first indexed radio track, streams bounded interleaved PCM frames from the native session, and stops/releases playback on activity destruction. No new decoder or proprietary audio data was added.
- Full native suites (10/10), Flutter analyze and Flutter tests (6/6) pass. Signed ARM64 debug APK SHA-256: `38c9444c51943ff69403a2f6dd5b3fb5c944be87eafd419e79fd0f1bf253506a`.
- iOS AVAudioEngine output remains pending Apple SDK/device verification; textdraw GPU composition, passenger seat visuals, 0.3DL models and streaming/collision optimization remain shared-engine follow-ups.

## Streaming and collision stability
- Tightened the world cache load guard to reject exhausted decoded-byte budgets before subtraction, preventing budget underflow during rapid camera movement. Existing LOD-linked visibility selection, cell-indexed collision broad phase, bounded asset cache and openSA population/traffic services remain reused.
- This change is intentionally small and preserves the established memory/streaming limits; full wall collision and mobile GPU profiling still require device fixtures.

## Android textdraw presentation milestone
- Connected queued protocol textdraws to an Android overlay layer through JNI. Global/player textdraw IDs, normalized positions, UTF-8 text and selectable state are rendered as touchable native views; selection sends verified RPC 83 through the shared session. Views are bounded and expire to avoid unbounded overlay/memory growth.
- Full native suites (10/10), Flutter analyze/tests (6/6) pass. Signed ARM64 debug APK SHA-256: `0eb1896bd6da5c91bcbce5067c4c2d1195b16dd8322bf5c4c6cbbcff6ad7e3fa`.
- This is implemented and host-build tested; GPU-native composition, iOS textdraw host rendering, 0.3DL model registration, passenger seat visuals and Apple audio verification remain pending.

## iOS textdraw presentation milestone
- Added iOS native textdraw overlays sourced from the shared `GameplaySession` queue. Textdraws are positioned in normalized view coordinates, honor selectable state, and send RPC 83 on tap; labels are bounded by a ten-second lifetime to prevent overlay leaks.
- This Objective-C++ path is source-integrated but cannot be compiled here because no macOS/Xcode/iOS SDK is available. Android behavior remains unchanged and the ARM64 APK is still reproducibly built.

## Passenger packet and iOS audio milestones
- Added authoritative packet-211 passenger encoding and `SampClientSession::send_passenger_sync`, with a round-trip synthetic fixture covering IDs, seat/drive-by word, direct compressed health/armour bytes, keys and position. This provides the outgoing synchronization path; local seat selection and physical seat animations still require vehicle-model seat metadata.
- Added an iOS `AVAudioSourceNode` bridge that pulls interleaved PCM from the existing shared `RadioStream` APIs into `AVAudioEngine`, with lifecycle cleanup. It is source-integrated but awaits Apple SDK/device compilation; Android playback remains unchanged.
- Native suites pass 10/10, Flutter analyze/tests pass, and the rebuilt ARM64 debug APK SHA-256 is `07b7c73514bd87a0f6457b3262d1f7d8bb2e7f728dd36b5f1f3f41d4570bedba`.

## Local passenger gameplay milestone
- Added seat-aware passenger occupancy to `VehiclePool` (bounded seats 1–3), local passenger enter/exit state and shared world queries. Gameplay ticks now compute a side-seat position and send authoritative packet 211 through the existing legacy transport while preserving driver packet 200 behavior.
- Added packet-211 encoder coverage and retained the existing passenger decoder fixture. Native suites pass 10/10; Flutter analyze/tests pass; ARM64 debug APK SHA-256 is `d32612f955bac0f15aa38183a06cd144a46af24d3f7e38d6644995df9d916aac`.
- Seat transforms are conservative side offsets because stock vehicle DFF seat-frame conventions are not present in all lawful assets; detailed per-model seat bones and passenger animation remain device/asset dependent.

## Collision and seat metadata milestone
- Added bounded horizontal collision resolution against steep COL faces for walkers and vehicles. Movement now resolves wall penetration over multiple passes while preserving the existing walkable-ground trace and openSA vehicle physics adapter.
- Added per-model vehicle seat metadata with validated local offsets and a world-space passenger position query. Passenger packet 211 now uses the selected seat transform instead of a fixed side offset, preserving the existing SA-MP transport and MTA adapter boundary.
- Native Makefile audio/population tests pass, and the full gameplay regression source was rebuilt and executed with GCC 14.2. Flutter, Android and Apple SDK verification remain environment-dependent.

## Traffic, action animation, audio mixing and contact milestone
- Added a bounded `TrafficSimulation` over openSA path nodes and connected it to `GameplayWorld`, with deterministic nearest-node spawning and capped agent updates for future pedestrian and vehicle presentation.
- Extended `AnimatedCharacter` with explicit entering, seated and exiting IFP action clips. Missing action clips fall back to locomotion, preserving existing character rendering and network state.
- Added a reusable `AudioMixer` for openSA SFX PCM voices and looping engine output with bounded voice count, gain clamping and saturating 16-bit mixing. Added Makefile regression coverage.
- Vehicle pools now resolve local vehicle-to-vehicle contacts with bounded separation and speed damping. Native population, radio, mixer, traffic and gameplay regressions pass with GCC. No Android or Flutter rebuild was attempted because those SDKs remain unavailable.

## Ambient simulation and environment milestone
- Added explicit traffic authority control. Ambient agents run only in `ambient` mode and are cleared when the multiplayer backend selects `server_managed` or `disabled`, preventing conflicts with SA-MP or future MTA entities.
- Added sky colour outputs, animated water phase, normalized day/night time wrapping and weather-aware lighting state to `EnvironmentData`. Existing timecyc and water parsers remain the source of user-provided data.
- Exposed openSA SFX banks through the shared `GameplaySession` audio mixer, including bounded one-shot playback and mixed PCM reads for Android AudioTrack or iOS AVAudioEngine hosts. Vehicle state now provides an RPM estimate for engine-audio gain selection.
- The native Makefile population, radio, mixer and traffic suites pass. All native test translation units pass GCC syntax checks. Flutter, Android SDK/NDK and `sdkmanager` are absent from this workspace, so APK restoration remains pending tool availability.

## Ambient rendering and Android mixer milestone
- Ambient pedestrian agents now spawn deterministically from authorized openSA path nodes (bounded to 24) and are rendered through the existing animated-character pipeline. Traffic authority remains explicit, so server-managed SA-MP/MTA entities are never replaced by local population.
- Android GLES preview composition now derives the clear colour from live `PreviewLighting` sky gradients and water phase instead of a fixed debug colour. The existing environment timecyc/water state therefore reaches the visible mobile frame without changing the renderer boundary.
- Android `GameplayActivity` now streams `GameplaySession::readMixedFrames()` to a dedicated mono `AudioTrack` in addition to radio playback, with lifecycle cleanup. This connects openSA SFX/vehicle mixer output to the actual Android host. iOS continues to use the source-integrated AVAudioEngine bridge and awaits Apple SDK/device verification.
- Native CMake/CTest suites pass 10/10; Flutter analyze is clean and Flutter tests pass 6/6. The ARM64 APK build was attempted with the restored SDK, but Gradle could not create `/home/agent/.gradle/caches/9.5.0/transforms/.internal/locks`; a separate writable Gradle home lacks the cached distribution and network access is refused. No APK artifact is claimed from this run.
- 0.3DL remains intentionally unimplemented pending an authorized open.mp synthetic model fixture; no packet layout was guessed and no proprietary model data was added.

## Gradle cache recovery (37caa6a)
- The restored Gradle 9.5 distribution is already installed at `/home/agent/.gradle/wrapper/dists/gradle-9.5.0-bin/bvnork1r7n8i6kp5cnkibsc9q/gradle-9.5.0`. Do not change the wrapper version.
- The previous cache failure was caused by `/home/agent/.gradle/caches/9.5.0/transforms` being a broken symlink to `/dev/shm/aura-gradle-transforms`. Recover it with:
  `mkdir -p /dev/shm/aura-gradle-transforms/.internal/locks`
  and keep `GRADLE_USER_HOME=/home/agent/.gradle`.
- Offline Gradle configuration now proceeds through project configuration and Android tasks. The exact remaining missing artifacts are `io.flutter:armeabi_v7a_debug:1.0.0-95122026668d749d712dbdb069255e7385e5029f` and `io.flutter:x86_64_debug:1.0.0-95122026668d749d712dbdb069255e7385e5029f`. Cached Flutter engine Maven artifacts include `arm64_v8a_release`, but no debug ABI artifacts are present. Network access is refused, so no APK was produced in this recovery attempt.
- Reproduction command:
  `GRADLE_USER_HOME=/home/agent/.gradle /home/agent/.gradle/wrapper/dists/gradle-9.5.0-bin/bvnork1r7n8i6kp5cnkibsc9q/gradle-9.5.0/bin/gradle -p android assembleDebug --offline`
- Disk space was approximately 1.1 GB free; `/tmp`, `/workspace` and `/home/agent` are writable. No Gradle/dependency versions were changed.

## ARM64-only Flutter build follow-up (5f9bd43)
- Android has no ABI filter that would safely eliminate Flutter's engine resolution; the requested `-Ptarget-platform=android-arm64` is passed by Flutter and the native module remains unchanged. No ARMv7/x86 artifacts were downloaded or fabricated.
- Cached engine Maven artifacts were inspected: `io.flutter:arm64_v8a_release` is present, while `io.flutter:arm64_v8a_debug`, `io.flutter:armeabi_v7a_debug` and `io.flutter:x86_64_debug` are absent. The exact debug blocker remains the latter two artifacts reported by Gradle plus the missing ARM64 debug artifact.
- The exact command `flutter build apk --debug --target-platform android-arm64 --split-per-abi --no-pub` therefore cannot resolve a debug engine offline. A release attempt using the cached ARM64 release artifact was started with `GRADLE_OPTS=-Dorg.gradle.offline=true`; it did not reach packaging in the available run and produced no APK. No release binary was substituted into debug and no artifact is claimed.
- Preserve the writable cache recovery: recreate `/dev/shm/aura-gradle-transforms/.internal/locks` for the existing symlink and use `GRADLE_USER_HOME=/home/agent/.gradle`.

## Traffic presentation and Flutter Maven connectivity (221bff5)
- A single connectivity probe to the official Flutter artifact repository succeeded (`storage.googleapis.com/download.flutter.io`, HTTP 200). The exact ARM64 debug build was retried online without changing versions or substituting binaries, but Gradle did not reach packaging in this run; no APK is claimed. Avoid repeating builds until the engine artifacts are visibly cached.
- Traffic agents now retain their path heading and ambient vehicle agents render through a resident lawful vehicle mesh when one is loaded. This complements the existing animated pedestrian rendering and preserves explicit server-managed traffic authority.
- Native CMake/CTest remains 10/10 passing. Flutter analyze passes and Flutter tests pass 6/6. No iOS SDK is available for device compilation; 0.3DL remains blocked pending an authorized synthetic fixture.

## ARM64 packaging diagnosis (a004740)
- Previous online packaging logs identify the concrete failure before APK packaging: the `jni` Flutter plugin configured an `armeabi-v7a` CMake link and the NDK linker could not find `crtbegin_so.o`, `liblog`, `libm`, `libdl` or `libc` in that ABI's sysroot. This was not a Flutter Dart or renderer failure.
- An app-level `ndk.abiFilters += "arm64-v8a"` was tested, but Flutter's `split-per-abi` configuration rejects overlapping ABI filters (`arm64-v8a`), so it was removed rather than changing the build contract. The requested ARM64 command still did not reach packaging in this environment. Do not substitute binaries or downgrade dependencies.
- Shared engine work remains host-testable: traffic headings and resident-mesh vehicle presentation are implemented; actual GLES water geometry and Apple audio output remain device/SDK work. 0.3DL still requires an authorized synthetic model fixture before protocol implementation.

## JNI NDK sysroot verification (f6062a0)
- NDK `28.2.13676358` is complete for ARM64: startup objects are present under `toolchains/llvm/prebuilt/linux-x86_64/sysroot/usr/lib/aarch64-linux-android/<api>/` (including `crtbegin_so.o` for API 21). The NDK has no `arm-linux-androideabi` sysroot startup objects, so the prior `armeabi-v7a` failure is expected for this installed r28 package, not a corrupt download.
- Generated JNI CMake caches confirm `ANDROID_ABI=arm64-v8a` and `ANDROID_PLATFORM=android-21` for the valid configuration. The failing cache was the separate `armeabi-v7a` configuration, whose sysroot path cannot exist in this NDK.
- The JNI plugin's cached Gradle script was locally tested with `ndk.abiFilters 'arm64-v8a'`, but this is a pub-cache modification and is not part of the repository. The requested single-architecture Flutter build still did not reach packaging in this environment, so no APK is claimed and no plugin source was removed or committed.

## Focused NDK recovery (b76aea8)
- Verified the installed package metadata is exactly `Pkg.Revision = 28.2.13676358` and the installation is approximately 1.7 GB. ARM64 API-level startup objects are present under the LLVM sysroot.
- The installed package has no `sysroot/usr/lib/arm-linux-androideabi` directory or ARMv7 startup objects. No official NDK archive is cached locally, so restoring only those files was not possible without re-downloading the full package. The temporary `jni` pub-cache ABI filter was reverted.
- One single-architecture `flutter build apk --debug --target-platform android-arm64 --no-pub` attempt was made after reverting the temporary edit; it did not reach packaging. Native CTest remains 10/10. No APK is claimed.

## Shared environment lighting milestone (bbb5b17)
- Extended `PreviewLighting` with fog colour and density derived from authoritative timecyc sky-bottom values and weather index. Android GLES now applies depth-based atmospheric fog in the textured fragment shader while preserving the existing sky gradient and water phase inputs.
- Native CMake/CTest passes 10/10; Flutter analyze passes and Flutter tests pass 6/6. Android APK work remains suspended until a complete official NDK package is available. iOS Metal/audio and true water geometry still require platform host implementation; no proprietary assets or guessed 0.3DL layouts were added.

## Cross-platform environment/audio follow-up (0eb1e03)
- iOS Metal scene clear colour now follows the shared sky lighting on initial and replacement scenes, keeping weather/timecyc transitions consistent with Android. The iOS audio source node now consumes the shared mixed PCM API, so SFX/engine voices use the same AVAudioEngine path as radio data; Apple SDK/device compilation remains unavailable here.
- Native CTest remains 10/10. True WaterDat polygon geometry is still pending a scene-level water surface contract; no guessed geometry or proprietary assets were introduced. Android APK troubleshooting remains suspended pending the complete NDK package.

## Water surface contract milestone (5038be9)
- Added validated `EnvironmentData::water_polygons()` exposure and bounded `build_water_surface()` generation. WaterDat triangles and quads are triangulated into interleaved XYZ/flow vertices (maximum 512 polygons), preserving parsed coordinates and wave-flow metadata.
- Exposed the generated surface through `GameplayFiles`/`GameplaySession::water_surface()` for Android GLES, iOS Metal and future MTA scene consumers. This is a shared contract; hosts can animate vertices using `PreviewLighting.water_phase` without duplicating WaterDat parsing.
- Native CTest passes 10/10; Flutter analyze and tests pass 6/6. APK troubleshooting remains suspended pending the complete NDK package. Metal/GLES draw submission of the new water vertex stream remains the next host-renderer slice; no proprietary assets or guessed protocol layouts were added.

## Water scene integration milestone (98b7c2c)
- `GameplayWorld::frame()` now carries the bounded WaterDat vertex stream in `PreviewScene.water_vertices`; `GameplayFiles` constructs it from the validated environment parser and `GameplaySession::water_surface()` remains available to host renderers.
- Added a synthetic quad WaterDat regression fixture covering triangulation, height preservation and flow metadata. Native CTest passes 10/10.
- Android GLES/iOS Metal buffer submission and swimming interaction remain the next host-specific consumers; APK work remains suspended pending a complete NDK package. No protocol layouts or proprietary assets were introduced.

## GPU water rendering milestone (05fb623)
- Android GLES now consumes `PreviewScene.water_vertices` through a bounded transient vertex buffer and dedicated translucent water shader. Parsed flow metadata drives phase-based wave displacement; depth writes are disabled only for the water pass and restored afterward, leaving world batches unchanged.
- iOS Metal now submits the shared water stream through the existing preview pipeline with bounded allocation and flow/phase wave deformation. The host keeps existing texture/depth resources and scene lifecycle cleanup.
- Native CTest passes 10/10. This is source-integrated host rendering; iOS device compilation remains unavailable. APK troubleshooting remains suspended pending the complete NDK package.

## Swimming and buoyancy milestone (ef06acc)
- Added a shared water-aware locomotion state. `GameplayController` accepts a validated water level, applies bounded buoyancy/clamping, suppresses falling while submerged and reports `Locomotion::swimming` for animation selection. `GameplayWorld` derives the level from the active WaterDat surface stream.
- Existing mobile controls and server-authoritative entity paths are unchanged; swimming is local movement state and does not override SA-MP/MTA remote authority. Native CTest remains 10/10. APK troubleshooting stays suspended.

## Remote swimming animation state (5e136b1)
- Remote player animation flags now recognize the verified swimming state bit and select `Locomotion::swimming`; existing IFP clip fallback remains safe when a custom swimming clip is unavailable. This extends remote synchronization without inventing packet layouts.
- Native CTest passes 10/10. Android APK troubleshooting remains suspended pending the complete NDK package.

## Skeletal pose blending milestone (8374d46)
- Added `AnimatedCharacter::sample_blended`, which interpolates IFP/HAnim bone rotations in skeletal space, normalizes quaternion-like rotation weights, blends translations when present, then skins once. This avoids vertex-space popping and is available to locomotion, swimming and remote-player transitions.
- Native CTest passes 10/10; Flutter analyze and tests pass 6/6. The API is host-testable; iOS device rendering remains SDK-dependent and APK work stays suspended.

## Vehicle suspension/contact milestone (1586f48)
- Local vehicle updates now perform bounded four-corner GroundCollision traces after the openSA physics step, apply spring-like vertical correction and damp speed on penetration/height error. Network vehicle poses remain authoritative and are not locally integrated.
- Native CTest passes 10/10. APK troubleshooting remains suspended pending the complete NDK package.

## Remote interpolation stability (fd81461)
- Remote players now retain a bounded snapshot velocity estimate and apply a small capped extrapolation during interpolation. This reduces visible stutter between SA-MP snapshots while keeping server positions authoritative and preventing unbounded prediction.
- Native CTest passes 10/10. APK troubleshooting remains suspended.

## GLES frame allocation optimization (deed097)
- Android GLES now reuses a thread-local vertex scratch buffer for fitted world batches, eliminating repeated per-batch vector allocations while preserving bounded texture-cache limits and existing draw ordering.
- Native CTest passes 10/10. APK troubleshooting remains suspended pending the complete NDK package; no build retry was made.

## Custom model runtime loading (65724ec)
- Added `GameplayFiles::load_custom_vehicle` and `GameplaySession::load_custom_vehicle` as the authorized resource-manager entry point for DFF/TXD replacement. It validates model ID/extensions, uses existing bounded DFF/TXD readers and atomically installs the parsed mesh through the normal vehicle pool.
- This deliberately does not guess 0.3DL registration/download wire layouts; the SA-MP backend must call this only after verified registration and resource integrity checks. Native CTest remains 10/10. APK troubleshooting remains suspended.

## Persistent custom resource cache (d228171)
- Added `GameplaySession::cache_and_load_custom_vehicle`, which copies authorized DFF/TXD resources into a bounded caller-selected cache directory and installs them through the existing validated runtime loader. This provides persistent replacement behavior without duplicating RenderWare parsing.
- Wire-level 0.3DL registration/download remains gated on an authoritative fixture; no packet layout was guessed. Native CTest remains 10/10 and APK troubleshooting stays suspended.

## Custom resource recovery hardening (01a7be2)
- Persistent custom DFF/TXD installation now copies to `.part` files, rejects zero-length resources, and renames atomically into the cache before runtime parsing. Interrupted downloads therefore cannot replace a previously valid model; a later verified retry can safely recover.
- No authoritative 0.3DL registration/download fixture or source is present locally, so wire integration remains intentionally gated rather than guessed. Native CTest remains 10/10.

## Upstream protocol checkpoint (e7ae29a)
- Official `raw.githubusercontent.com/openmultiplayer/open.mp` is reachable, but a depth-1 blob-filtered checkout stalled before yielding source files in this environment. No unverified 0.3DL or MTA packet layouts were copied or guessed.
- Existing validated DFF/TXD runtime loading and atomic cache recovery remain intact. Native CTest passes 10/10; Flutter analyze and tests pass 6/6. APK troubleshooting remains suspended.

## open.mp custom-model definitions (c2cb578)
- Used the GitHub tree API and retrieved only `Shared/NetCode/custommodels.hpp` plus the server custom-model implementation. The source is MPL-2.0 and verifies RPC IDs 179 (ModelRequest), 181/182 (DFF/TXD requests), 183 (ModelUrl), 184 (FinishDownload) and 185 (DownloadCompleted), including checksum/size fields and model metadata.
- Added `aura/samp_custom_models.hpp` with those verified IDs and bounded metadata types. Full transport queue/download integration remains the next implementation slice; no packet layout was guessed beyond the authoritative header. Native/Flutter suites remain green and APK troubleshooting is suspended.

## Verified custom-model RPC decoding (6a4711d)
- Added bounded decoders for open.mp RPC 179 `ModelRequest` (39-byte field layout, checksums/sizes/time/world metadata) and RPC 183 `ModelUrl` (marker, file type, CRC32 and dynstr8 URL). Oversized, malformed or zero-sized resources are rejected before cache/runtime handling.
- Native CTest remains 10/10. Download queue/session installation and synthetic round-trip fixtures remain the next step; no proprietary assets or unverified layouts were introduced.

## Active custom-model session integration (52e9dfe)
- `SampPacketEvent` now surfaces verified RPC 179 model metadata and RPC 183 download URLs during active session decode.
- `SampClientSession` now emits verified RPC 181/182 checksum requests and RPC 185 download-completed signaling, gated on connected/playing state and bounded to 32-bit checksums.
- Native CTest remains 10/10. Asynchronous HTTP transport and custom character/world-object installation still require host resource-manager wiring; no packet layouts were guessed.

## Automatic model request lifecycle (1ec2968)
- Active `SampClientSession::poll()` now automatically emits verified RPC 181/182 checksum requests when RPC 179 metadata arrives. This connects server model registration to the existing resource URL/cache pipeline without inventing extra fields.
- Native CTest remains 10/10. URL transport, checksum verification and final RPC 185 timing still require the host downloader/session resource manager; APK troubleshooting remains suspended.

## 0.3DL download boundary (9f72f7a)
- RPC 183 URLs are decoded and RPC 181/182 requests are emitted automatically. The remaining asynchronous HTTP downloader cannot be completed safely in the current native target without introducing an HTTP dependency/host transport contract; no such license-compatible component is present in Aura's native build.
- RPC 184/185 lifecycle timing must remain behind that downloader completion callback. Do not send completion on URL receipt. Native/Flutter regression suites remain the validation gate; APK troubleshooting stays suspended.

## Shared async resource transport contract (c8ce424)
- Added `aura/resource_transport.hpp`, a host-neutral asynchronous fetch contract with bounded request metadata, completion results and cancellation tokens. Flutter/Dio, Android `HttpURLConnection` JNI and iOS `NSURLSession` can implement it without blocking RakNet polling or rendering.
- Native CTest remains 10/10. The contract is source-integrated; platform bridge wiring and mock transport fixtures are the next host milestone. RPC 185 remains gated on verified completion.

## Platform resource transport adapters (fd959de)
- Added Android `ResourceHttpTransport.kt`: bounded asynchronous `HttpURLConnection` downloads, timeout handling, cancellation tokens, non-2xx rejection and partial-file cleanup. It is isolated from RakNet/render threads and ready to bridge into the shared C++ contract.
- Added iOS `resource_transport.mm` source adapter using `NSURLSessionDownloadDelegate`; completion receives a temporary URL/error for checksum validation and atomic cache rename by the host.
- Native CTest remains 10/10. Android/iOS SDK compilation and C++ callback wiring remain host-integration work; APK troubleshooting stays suspended.

## Resource transport integration status (6d53143)
- Android and iOS platform adapters are source-integrated but not yet wired into `GameplaySession` callbacks: the native C++ session still needs a host-owned transport instance and JNI/Objective-C++ completion bridge before RPC 183 can trigger downloads.
- Native CTest passes 10/10; Flutter analyze and tests pass 6/6. Platform compilation/device verification remains unavailable, so no completion RPC is sent speculatively.

## Native resource callback bridge (b00d063)
- `GameplaySession` now accepts a host-owned `ResourceTransport` and exposes a thread-safe boundary method for asynchronous completion results. Results are queued for gameplay-thread consumption and rejected when no active transport/session exists, preventing stale callbacks after disconnect.
- Native CTest passes 10/10. JNI/Objective-C++ adapters still need platform-specific callback registration and RPC 185 sequencing; APK troubleshooting remains suspended.

## Resource transport session integration (30d7a4e follow-up)
- `GameplaySession` now accepts a host `ResourceTransport`, dispatches validated RPC 183 URLs, suppresses duplicate URLs, and tags callbacks with a monotonically increasing session generation. Callbacks arriving after transport replacement/disconnect are discarded.
- Completion callbacks are mutex-protected and exposed through `take_resource_results()` for application on the gameplay thread; no downloader callback mutates world/render state directly.
- Shared `resource_crc32` implements the protocol CRC32 polynomial for host-side size/checksum verification before cache installation. Platform adapters remain source-integrated (Android `HttpURLConnection`, iOS `NSURLSession`) and require their respective SDK builds for compilation.
- Selective MTA retrieval remains license-gated: the upstream tree API identified `CDownloadableResource` and `CResourceFileDownloadManager` as the relevant GPL-3.0 client resource code. No GPL source was copied into Aura (GPL-3.0 project integration approval is still required).

## Resource installation completion
- `install_resource_results(cache_dir)` now consumes the completion queue on the gameplay thread, enforces non-zero file size, expected size and CRC32 (when supplied), then installs through a `.part` file followed by an atomic rename.
- RPC 183 metadata is retained long enough to dispatch DFF/TXD downloads; duplicate URLs are suppressed and RPC 184/185 send paths remain in `SampClientSession` for the verified finish/completed sequence.
- Character/world-object runtime replacement is not enabled by this batch: the existing shared loader supports atomic character and vehicle replacement, while world-object model registration still needs a verified open.mp fixture and a world object replacement API.
- Added `resource_transport_test` for deterministic CRC/request fixtures. Platform adapters remain source-integrated and require Android/iOS SDK compilation for host callback registration.
- Android now exposes `GameplayNative.installResourceResults()` through JNI and the gameplay activity drains verified completions into its app cache on the periodic gameplay tick. The actual Java transport object injection remains pending the dedicated platform SDK bridge build; no APK build was attempted.

## Mobile rendering performance (e5a43e4 follow-up)
- Android GLES now grows one persistent vertex buffer geometrically and updates it with `glBufferSubData`; water and world batches reuse the same allocation instead of issuing a fresh storage allocation every draw.
- iOS Metal now reuses a shared `MTLBuffer` for world and water geometry, growing only when a larger batch requires it.
- Added `performance_benchmark` (120 simulated 1 MiB streaming frames) to provide a repeatable host-side upload/streaming baseline. Run `/tmp/aura-native-build/performance_benchmark` for the measured milliseconds.
- Latest host benchmark: `streaming_upload_sim_ms=7.91569` for 120 simulated 1 MiB frames (machine-dependent; rerun the binary for current hardware).
- Added `GameplaySession::load_cached_character()` as a bounded runtime replacement entry point for validated cached character DFF/TXD pairs. World-object replacement remains gated on an authoritative model-registration fixture rather than guessed packet layouts.
- JNI declaration audit found no missing Android native methods. MTA wire implementation remains intentionally separate from SA-MP; no GPL-3.0 client code has been copied.
- Resource lifecycle cleanup is now explicit: `GameplaySession` cancels all pending transport tokens and advances the generation on SA-MP disconnect and destruction, preventing callbacks from a replaced session from reaching gameplay state.
- Current benchmark rerun: `streaming_upload_sim_ms=8.02119` for 120 simulated 1 MiB frames.
- SA-MP passenger broadcasts now retain the verified seat index (`drive_by_seat_weapon & 0x3`) in each remote-player state, so passenger rendering can distinguish driver/front/rear occupancy while preserving server-authoritative position updates.
- Current benchmark rerun: `streaming_upload_sim_ms=9.47392` (120 simulated 1 MiB frames; host timing varies).
- Android gameplay host now exposes synchronized local health, armour and money state through JNI (`localHealth`, `localArmour`, `localMoney`) for HUD composition; spawn resets health/armour to authoritative defaults. Current benchmark rerun: `streaming_upload_sim_ms=9.3075`.
- Android gameplay host now presents a visible multiplayer HUD (health/armour, money, local clock, connection status/chat) and a lightweight compass minimap overlay using only platform primitives; no proprietary GTA assets are copied. iOS can consume the same shared health/armour/money state through its existing GameplaySession bridge.
- Latest benchmark: `streaming_upload_sim_ms=14.1517` for 120 simulated 1 MiB frames (host timing varies).
- Android HUD now includes visible horizontal health and armour bars; iOS network HUD includes the same synchronized HP/armour/money state. Latest benchmark: `streaming_upload_sim_ms=10.7217`.
- Server-authoritative local death state is now derived from verified PlayerFootSync health/armour fields for player id 0; spawn RPC acceptance resets the state. This gives hosts a deterministic dead/respawn transition without inventing a new wire packet.
- Latest benchmark: `streaming_upload_sim_ms=21.5799` (host timing varies).
- Authoritative open.mp tree retrieval identified `Shared/NetCode/object.hpp` (MPL-2.0) with verified RPC IDs: CreateObject 44, DestroyObject 47, MoveObject 99, StopObject 122, SetObjectPosition 45 and SetObjectRotation 46. The source was inspected selectively; no GPL code was copied. Object runtime support still requires a bounded world-object registry/renderer integration.
- Five consistent benchmark runs: 9.6174, 7.89524, 7.74187, 8.14184, 7.63438 ms. Minimum 7.63438 ms, median 7.89524 ms, maximum 9.6174 ms. The earlier 21.6 ms result was host variance, not a persistent regression.
- Implemented bounded decoders for verified object RPCs 44/45/46/47/99/122 and connected create, transform, move/stop and destroy events to a server-authoritative `GameplaySession` object registry. Regression fixtures cover create, destroy and transform payloads. Renderer model loading for these objects remains the next step because the existing world renderer has no dynamic object replacement API yet.
- Object MoveObject (99) events now retain target position/rotation and speed and are interpolated each gameplay tick; StopObject/DestroyObject remove movement state. This provides deterministic server-authoritative transforms before renderer model binding.
- Dynamic synchronized objects now flow into `GameplayWorld::frame()` and produce bounded render batches with synchronized camera-relative transforms; destroy removes the batch immediately. The shared path is consumed by Android GLES and iOS Metal. Model-specific DFF/TXD replacement remains pending asset-name resolution, while the fallback marker geometry guarantees visibility for server-created objects.
- Added `GameplayFiles::load_custom_object_model(model,dff,txd)`: validated DFF/TXD resources are decoded with the existing RenderWare loaders and bound to dynamic network objects by model ID. `GameplayWorld::frame()` now emits actual mesh batches for registered models and uses marker geometry only when no model is registered.
- 0.3DL completion now maps validated downloaded `.dff`/`.txd` pairs to `<new_id>.dff/.txd` in the atomic cache and automatically activates the model after `install_resource_results()`. This reuses the existing model-ID metadata and avoids a second asset pipeline.
- 0.3DL character metadata (`type == 1`) now installs validated pairs as `character.dff/.txd` and activates them through the existing character loader on the gameplay thread. Standard object-ID discovery still depends on exposing the IDE model index from `WorldWindow`; no guessed mapping was added.
- Added a bounded `WorldWindow::find_model_asset(int)` lookup over already-resident archive assets and automatic binding for numeric model-name matches. This reuses existing IMG/DFF/TXD residents without inventing an IDE mapping; unmatched IDs continue using the fallback marker.
- Exposed the parsed openSA `IdeDb` object mapping through `GameplayFiles::standard_object_model()` and `GameplaySession::standard_object_model()`, returning authoritative model/TXD names for a server object ID. This is read-only and bounded; on-demand archive loading can now use the actual IDE names instead of numeric filename guesses.
- Added a separate bounded dynamic collision layer to `GroundCollision`: `append_dynamic`, `remove_dynamic`, and `clear_dynamic` preserve the static face/index set while rebuilding only dynamic faces keyed by server object ID. The layer enforces a 512-object cap and invalidates the spatial index on updates. Gameplay wiring still requires COL payload availability for each streamed model.
- Dynamic collision is now wired to synchronized object lifecycle: standard IDE model names resolve against configured COL archives on CreateObject, MoveObject and transform updates; DestroyObject and disconnect remove the instance. Existing static collision remains unchanged and the spatial index rebuilds only after dynamic mutations.
-
## Android APK recovery checklist (authorized session)
1. Set `PATH=/tmp/aura-flutter/bin:/tmp/aura-android-sdk/platform-tools:$PATH`, `ANDROID_SDK_ROOT=/tmp/aura-android-sdk`, `ANDROID_HOME=/tmp/aura-android-sdk`, and `GRADLE_USER_HOME=/tmp/aura-gradle-home`.
2. Verify `/tmp/aura-android-sdk/ndk/28.2.13676358/sysroot/usr/lib/arm-linux-androideabi` and `aarch64-linux-android`; the current NDK has `source.properties` but its sysroot library tree is absent/incomplete.
3. Restore the official NDK 28.2.13676358 package with `sdkmanager --install "ndk;28.2.13676358"` after licenses/network are available; do not substitute another NDK.
4. Restore the Gradle 9.5.0 distribution in `/tmp/aura-gradle-home/wrapper/dists/gradle-9.5.0-bin/`; the current `.part` is incomplete and the wrapper fails with `java.net.ConnectException: Connection refused` before compilation.
5. Re-run `flutter build apk --debug --target-platform android-arm64 --no-pub`, then verify `apksigner verify`, `zipalign -c -P 16 4`, ARM64 `libaura_gl_preview.so`, manifest activity registration, and SHA-256.
-
## iOS priority recovery
- Current execution host is Linux x86_64 (`6.18.64`); `xcodebuild` and `xcrun` are unavailable, and no macOS/Xcode/iOS SDK paths exist. A genuine ARM64 IPA cannot be compiled or signed here.
- iOS source integration remains present in `native/platform/ios/mesh_preview_metal.mm` and `resource_transport.mm`; device/Xcode compilation is the remaining verification blocker. Android recovery is suspended indefinitely per the current priority.
- iOS project audit: `ModelPreview.mm`, `mesh_preview_metal.mm`, native C++ sources and Metal/MetalKit are members/link inputs. AVFoundation is linked for all Debug/Release configurations. `resource_transport.mm` is now explicitly a Runner source-phase member and `AuraMeshPreviewView` owns its NSURLSession transport, installs completed resources on the gameplay tick, and cancels it on disconnect/destruction. Apple compilation remains unverified on Linux.
- Unsigned IPA commands on macOS/Xcode: `flutter pub get`; `flutter build ios --release --no-codesign`; then archive with `xcodebuild -workspace ios/Runner.xcworkspace -scheme Runner -configuration Release -sdk iphoneos -archivePath build/AuraMP.xcarchive archive CODE_SIGNING_ALLOWED=NO`; export an unsigned IPA from the archive for later signing. Verify with `file Payload/Runner.app/Runner` and `shasum -a 256 AuraMP.ipa`.
- iOS runtime hardening: NSURLSession delegates now cancel downloads as soon as expected/max bytes are exceeded; transport ownership remains session-scoped and cancellation invalidates sessions. AVAudioSession is configured for mixed playback, pauses/resumes across interruption notifications, and is deactivated during view teardown. Native Makefile regression suite (`make -C native test-opensa`) passed; Flutter analyze and all 6 Flutter tests passed in this Linux workspace.
- iOS gameplay presentation: the Metal host now includes a synthetic, asset-free circular minimap overlay with player world position and heading, synchronized with the gameplay tick; HUD/chat remains visible alongside health, armour and money. The shared `player_heading()` getter keeps orientation source-of-truth in GameplayWorld. Existing normalized control layouts continue to switch between walking, swimming and driving contexts. The minimap’s streamed road/marker data and iOS runtime behavior remain device-verification items.
- Minimap integration now consumes bounded openSA `PathData` road nodes and exposes nearby synchronized vehicle, remote-player and ambient traffic markers through `GameplaySession`. The iOS overlay clips to a circular map, rotates by player heading, and renders road points plus relative markers. This is source-level verified; Metal touch/device rendering remains unverified on Linux.
- Custom character cache isolation: 0.3DL character DFF/TXD resources are now installed under their positive model IDs instead of the shared `character.*` names; the legacy name remains only as an ID-zero fallback. Added a regression assertion that simultaneous IDs 30001 and 30002 resolve to distinct cache paths. Existing active-character rendering remains server/session selected; per-remote-skin device rendering is still runtime verification work.
- Native suite run: all 12 non-live executables passed individually (`img_archive_test`, `renderware_test`, `opensa_physics_test`, `opensa_environment_test`, `asset_discovery_test`, `opensa_population_test`, `opensa_audio_test`, `samp_connection_test`, `gameplay_test`, `performance_benchmark`, `resource_transport_test`, `control_layout_test`). `samp_live_test` was not run because it requires an explicitly authorized live server. Flutter analyze and all 6 Flutter tests passed.
- iOS release stabilization audit: source ownership is ordered (`GameplaySession::disconnect_samp()` cancels downloads before the transport is destroyed), Metal/MetalKit/AVFoundation/UIKit linkage is present, and `resource_transport.mm` is in the Runner Sources phase. ASan+UBSan builds of `samp_connection_test` and `resource_transport_test` passed with leak detection enabled. All 12 native suites passed again; no additional source bug was confirmed, so no gameplay rewrites were made.
- SA-MP compatibility pass: verified spawn RPC skin/custom-skin fields are now retained per remote player, with independent `(skin, custom_skin)` state and regression coverage for two simultaneous custom IDs. Existing animation, passenger, respawn/death and reconnect state paths remain unchanged and all native suites pass after rebuilding `gameplay_test`.
- Roleplay state groundwork: `GameplayWorld` now exposes bounded mutable interior and virtual-world state, checkpoint/race-checkpoint storage, and a capped server map-icon registry for minimap consumers. These APIs intentionally do not invent RPC layouts; authoritative packet wiring remains pending verified definitions. Regression coverage exercises state changes and cleanup; all 12 native suites and Flutter checks pass.
- Verified open.mp RPC layouts from `Shared/NetCode/checkpoint.hpp` and `pickup.hpp` (MPL-2.0): implemented bounded decoders for Set/DisableCheckpoint (107/37), Set/DisableRaceCheckpoint (38/39), PlayerCreatePickup (95), and PlayerDestroyPickup (63). Incoming packets now update/clear shared checkpoint and pickup state; malformed payloads are rejected. Added decoder regression fixtures. Text-label layouts were not guessed because the upstream read methods are intentionally unimplemented.
- Checkpoint/pickup state now reaches `GameplayWorld::frame()` as bounded marker geometry consumed by both shared Metal/GLES presentation paths. Markers are camera-relative and size-clamped; checkpoint disable and pickup destroy remove state. Actual DFF/TXD pickup replacement remains dependent on an available model mapping and uses the existing network-object loader when supplied.
- Pickup rendering now attempts authoritative IDE/IMG DFF/TXD resolution by model ID before using the bounded marker fallback. Shared interaction queries expose checkpoint entry and nearby pickup IDs for host/network handling; regression coverage verifies entry detection and cleanup. No unverified pickup response packet was invented.
- Map-icon compatibility: added bounded SetPlayerMapIcon/RemovePlayerMapIcon decoding (RPC 56/57, fixed 18-byte/1-byte payloads) and connected updates/removals to the existing minimap registry. Malformed packets are rejected and covered by `samp_connection_test`. The open.mp GitHub tree/server write source endpoint returned 503 during this pass, so text-label and interior RPC layouts remain explicitly blocked rather than guessed.
- Map icons are now consumed by the iOS minimap presentation: shared markers carry icon colour/type, and the Metal overlay renders each icon with its RGBA colour after circular clipping and heading rotation. All native and Flutter regression checks pass; device rendering remains unverified.
- Added a shared server-camera override with bounded FOV validation, smooth eye/target interpolation, explicit clear, and session accessors. The existing `GameplayWorld::frame()` path consumes this camera, so a verified camera/spectate RPC can bind directly without another renderer. No packet layout was guessed; protocol wiring remains pending direct authoritative serialization.
- Protocol retrieval status (latest pass): direct raw `https://raw.githubusercontent.com/openmultiplayer/open.mp/master/Shared/NetCode/textlabel.hpp` is available (200) and confirms the write fields, but its compressed-string read path is not supplied; `mapicon.hpp` and `camera.hpp` return 404 at those exact paths. No alternate server serialization file was available without a repository tree lookup, so camera/spectate, interior, accessories, vehicle customization and text-label decoding remain blocked rather than guessed.
- Pinned open.mp master revision `2b4a69dd606dc2f93e98b0f1ffe8801cc01633f5`. Direct `Shared/NetCode/core.hpp` inspection verified camera RPC layouts: 157 position (Vector3), 158 look-at (Vector3 + uint8 cut), 162 reset (empty), 82 interpolation (bit PosSet + two Vector3 + int time + int cut), 81 object attachment (uint16), and 126 player spectate (uint16 + uint8 mode). Implemented bounded decoders for 157/158/82 and connected them to the interpolated camera override; 162 clears it. Camera regression fixtures pass. Text-label compressed encoding remains unimplemented upstream and is not copied.
- Camera target completion: the existing camera override now tracks synchronized network objects, remote players and streamed vehicles. RPC 81 attaches to an object; RPC 126 selects a player spectate target; target destruction/stream-out automatically restores the normal camera. Target movement updates the interpolated eye/look-at each tick. All native and Flutter checks pass.
- Verified `core.hpp` layouts now cover interior/virtual-world/spectating: SetPlayerInterior RPC 156 and OnPlayerInteriorChange 118 (uint8), SetPlayerVirtualWorld 48 (int32), and PlayerSpectateVehicle 127 (uint16 vehicle + uint8 mode). Added bounded decoders, connected state transitions, and vehicle spectating through the existing camera attachment path. Malformed payload tests pass; accessories, vehicle customization and compressed text labels remain blocked without authoritative layouts.
- Direct `vehicle.hpp` inspection at pinned open.mp revision verified StreamInVehicle RPC 164 ordering for colour1/colour2, health, interior, door/panel/light/tyre damage and siren. `SampVehicleStream` now retains these verified fields while preserving existing pose/health handling. Component-slot count and accessory serialization were not copied without a complete authoritative definition.
- Vehicle appearance/damage metadata now propagates into `VehicleState` during RPC 164 streaming (colours, paintjob, damage masks, siren and body colours), preserving the existing physics/render ownership. Material tint, component geometry and siren audio presentation still require platform-specific asset/audio hooks; no guessed component-slot mapping was added. Interior state continues to drive `WorldWindow::update` filtering on each gameplay tick.
- Vehicle presentation audit: RenderWare textures are raw RGBA8, but the workspace contains no legally supplied `carcols.dat` palette or verified component/paintjob material mapping. Applying numeric colour IDs directly would fabricate colours, so material tinting and component geometry remain source-data blockers. All 12 native suites and Flutter checks pass unchanged; no placeholder tint was added.
- iOS release preparation: added `IOS_RELEASE_CHECKLIST.md` with source readiness, exact macOS/Xcode unsigned archive commands, ARM64 verification commands, and device-only gameplay/resource/audio checks. Linux sanitizer run (`samp_connection_test`, ASan+UBSan with leak detection) passed; all 12 native suites and Flutter checks passed. IPA compilation/signing remains unverified without Xcode/macOS.
- Added draft workflow `.github/workflows-draft/aura-ios-unsigned.yml` (intentionally outside `.github/workflows`): manual-only `macos-14` job, Flutter setup, unsigned Xcode ARM64 archive, direct IPA packaging, `file`/`lipo` architecture verification, SHA-256, and artifact upload. It has no push trigger and was not dispatched; move it into `.github/workflows` only after Actions quota approval.
- Draft workflow review: uses the Apple Silicon `macos-14` runner, records `xcodebuild -version`, iPhoneOS SDK version, host architecture and Flutter version, generates Flutter configuration with `--config-only` to avoid a redundant compile, archives once with Xcode, packages the unsigned IPA, and uploads IPA/checksum plus Flutter/Xcode logs. It remains inactive under `.github/workflows-draft` and was not triggered.
- Added a bounded, license-neutral `Carcols` parser with synthetic fixture coverage (`native/tests/carcols_test.cpp`). It accepts comma/space-separated RGB rows, ignores comments/malformed rows, caps input lines, and provides white fallback colours. Runtime discovery is ready to bind when an authorized `carcols.dat` path is supplied; no proprietary palette is bundled.
- Extended `Carcols` to recognize the standard `col`/`cars` section markers and retain bounded vehicle colour-combination entries alongside RGB palette rows. Synthetic fixtures cover both sections. Runtime material application still requires authorized palette discovery and verified RenderWare material-slot semantics; no fabricated tinting was added.
- Runtime Carcols discovery is now connected to `GameAssetPaths`/`GameplayFiles`: discovered `carcols.dat` is loaded automatically (bounded parser) and exposed read-only through `GameplaySession::carcols()`. Vehicle colour application remains intentionally separate from this discovery path.
- Validation from commit 72d1015 follow-up: all 12 native regression executables passed, standalone Carcols fixture passed, Flutter analyze reported no issues, and all 6 Flutter tests passed. ASan+UBSan `samp_connection_test` passed with leak detection. Five benchmark runs measured 10.0907, 9.83863, 16.3366, 9.53405 and 8.45241 ms (min 8.45241, median 9.83863, max 16.3366); checksum was stable at 116981760. These are host synthetic streaming-loop measurements, not device FPS.
- World streaming now uses a 15% hysteresis radius and retains decoded assets within a bounded two-budget cache, reducing boundary reload churn without unbounded growth. Five identical benchmark runs after this change measured 8.44524, 8.94916, 9.16645, 9.35187 and 10.3234 ms (min 8.44524, median 9.16645, max 10.3234); checksum remained 116981760. This synthetic host loop is not a device FPS measurement.
- Remote-player interpolation now tracks target age, adapts smoothing during packet gaps, and applies bounded velocity extrapolation (200 ms horizon). This improves loss/latency resilience without changing server authority. Five identical host benchmark runs measured 8.54703, 8.68946, 8.99173, 9.94271 and 11.3266 ms (min 8.54703, median 8.99173, max 11.3266; checksum 116981760). All 12 native suites, Carcols, Flutter analyze and Flutter tests passed; no device FPS or iOS runtime result is claimed.
- Remote vehicle interpolation now mirrors the target-age smoothing and bounded extrapolation path; `set_remote_pose` retains authoritative targets instead of snapping render state. The deterministic benchmark now reports RSS: five runs measured 7.82978–9.67379 ms (median 8.66561, max 9.67379), checksum 116981760, max RSS 2432 KB in this host process. This is not an iPad measurement.
- Added validated shared graphics settings with Low/Medium/High/Custom presets, render scale bounds, draw-distance bounds, and explicit 30/60 FPS targets. Presets update the existing world streaming radius without changing server authority; iPad device tuning remains unverified. Current five-run host benchmark: 10.2262–14.8141 ms (median 12.0862, max 14.8141), checksum 116981760, max RSS 2432 KB. All native suites, Carcols, Flutter checks and ASan/UBSan connection tests passed.
- Investigated the apparent benchmark increase with 20 identical runs on the current host: 7.71877–17.8858 ms, median 8.98359 ms, checksum 116981760, max RSS 2432 KB. The prior 12.09 ms median was host variance; no confirmed regression was found. iOS Metal now consumes persisted `AuraTargetFPS`, `AuraGraphicsQuality`, `AuraRenderScale`, and `AuraDrawDistance` preferences and applies the validated shared settings; actual iPad rendering remains unverified.
- Added collision-index rebuild instrumentation (`GroundCollision::index_rebuilds()`) to support deterministic stress testing and verify index reuse between unchanged queries. This is source-level instrumentation; a full incremental dynamic index replacement remains future work rather than being claimed complete. Native suites, Carcols, Flutter checks and ASan/UBSan passed in this pass.
- Dynamic collision storage now remains separate from the static spatial index. Create/move/remove updates replace only the affected object face vector, while ground trace queries test bounded dynamic faces without invalidating static cells. This removes full-index rebuilds from synchronized object updates; horizontal capsule resolution still uses the static index path and requires a follow-up integration. Five host runs measured 8.05916–9.74597 ms (median 8.58659), checksum 116981760, max RSS 2432 KB. All native suites, Carcols, Flutter checks and ASan/UBSan passed.
- Horizontal capsule resolution now shares the same face candidate path for static indexed faces and separately stored dynamic faces. Moving/rotating synchronized objects therefore affect walker collision without rebuilding static cells; dynamic faces remain bounded by the existing 512-object/geometry limits. All native suites, Carcols, Flutter checks and ASan/UBSan passed after this change.
- iOS Metal `drawableSizeWillChange` now applies the persisted bounded render scale (0.5–1.0) to the drawable resolution. This is source-level integration only; Xcode/device GPU behavior remains unverified. Native suites, Carcols and Flutter checks passed.
- iPad-oriented defaults are now initialized persistently on first Metal attach: Medium quality, 85% render scale, and 60 FPS. Existing preferences remain user-overridable; iOS compilation/device behavior is unverified.
- Added a user-accessible iOS graphics action sheet from the existing Controls menu. It offers Low/Medium/High/Custom (85%) presets, persists selections, applies them to the live GameplaySession and supports reset-to-defaults (Medium/85%/60 FPS). Source-level only; Xcode/device behavior remains unverified.
- iOS control layout now selects the swimming context from the shared locomotion state, while retaining safe-area positioning and multitouch handling for walking/driving. Native suites, Carcols and Flutter checks passed; iPad runtime behavior remains unverified.
- Locomotion animation transitions now use adaptive blending durations: 220 ms for swimming/airborne transitions and 140 ms for grounded movement, reducing abrupt state changes while preserving the existing skeletal blend path. Native suites, Carcols and Flutter checks passed.
- iOS Metal now uses three independently capacity-growing shared vertex-buffer slots. A slot is marked in-flight until its command buffer completion handler fires; frames skip safely when the next slot is still busy, and encoder failure clears ownership to avoid deadlock. World and water uploads use the frame-owned slot, preventing CPU overwrites of GPU-consumed data. This is source-level only; Xcode/GPU runtime remains unverified.
- VehiclePool now exposes bounded entry/exit transition states (`entering`, `seated`, `exiting`) with deterministic 250 ms progression, applied to both driver and passenger paths and reset on removal/disconnect. This is shared gameplay state for animation hosts; native suites, Carcols and Flutter checks passed.
- Added `native/tests/multiplayer_stress_test.cpp`, a deterministic simulated session fixture with 256 vehicles, 180,000 ticks (~30 simulated minutes), repeated driver transitions and removals. Linked host run: 9358.12 ms, 106 vehicles retained, max RSS 27492 KB, checksum 256. This is a host stress result, not iPad performance.
- Extended the stress fixture with deterministic packet drops (4,865), 20 reconnect cycles, and bounded streamed-object churn (79 active at completion). Host run: 8524.33 ms, max RSS 1932 KB, checksum 256. This remains a synthetic host test; no iOS/GPU result is claimed.
- The same stress fixture under ASan/UBSan with leak detection completed successfully: 17346.7 ms, max RSS 27492 KB, 20 reconnects, 4865 dropped packets, checksum 256. The RSS difference is sanitizer shadow/quarantine overhead, not an application leak; non-sanitized and sanitized runs use identical workload logic.
- iOS readiness audit: Metal triple-buffer slots are completion-handler owned and bounded by three capacity-growing buffers; asset-cache limits remain enforced by `WorldWindow` decoded-byte budgets. The draft workflow remains inactive under `.github/workflows-draft`, uses a macOS Apple-Silicon runner, and requires Xcode/iPhoneOS SDK plus Flutter setup before manual activation. No Xcode compilation has been performed on Linux.
- Vehicle streaming now applies the discovered Carcols primary/secondary palette colours to loaded vehicle vertex colours before shared rendering submission. The palette is server-resource/game-data sourced with white fallback for unavailable IDs; exact RenderWare material-slot semantics remain asset-dependent. Native suites, Carcols and Flutter checks passed.
- 3D text-label implementation remains intentionally deferred: authoritative open.mp server write fields are known, but the pinned source does not provide the required compressed-string client read path. The exact decoder dependency/layout is therefore a source blocker, not an iOS/runtime blocker.
- RakNet source verification: Facebook/Oculus `StringCompressor` is BSD-licensed and confirms a default English 256-symbol Huffman frequency table plus compressed bit-length prefix and RakNet BitStream bit ordering. Aura lacks the corresponding Huffman/BitStream implementation, so no incomplete decoder was imported; text labels remain blocked pending a complete compatible dependency or fixture.
- Added `graphics_settings_test.cpp` host coverage for bounded custom render scale, draw distance and 30/60 FPS validation. Existing iOS graphics action sheet persists presets and live applies settings; advanced editable field controls remain an iOS UI follow-up requiring Xcode/device verification.
- Added source-level `native/platform/ios/graphics_settings_panel.mm`: safe-area UIKit panel with Low/Medium/High/Custom selector, 50–100% resolution slider, bounded draw-distance slider, 30/60 FPS selector, live values, Apply/Cancel callbacks and draft-only state. It is ready for Xcode target membership and host callback wiring; Linux cannot compile UIKit.
- Registered `graphics_settings_panel.mm` in the Runner Xcode project file reference/group and application Sources build phase. The existing Controls button remains the presentation entry point; host callback wiring and UIKit compilation require macOS/Xcode verification.
- Completed graphics-panel callback wiring: added `graphics_settings_panel.h`, registered it in the Xcode project, routed the existing settings button to the panel, and applied draft values through weak-host callbacks to `GameplaySession`, Metal frame pacing and persistent defaults. Cancel leaves active settings untouched; the legacy Controls action sheet remains available through its selector.
- Added bounded thread-safe `DiagnosticLog` with 256-entry/512-byte caps, copy-out support and password/token/secret redaction. Host regression fixture covers eviction and sensitive-value handling; gameplay-host/UI integration remains a follow-up source task.
- GameplaySession now owns a bounded DiagnosticLog, records initialization/resource-discovery events, and exposes safe copy/event APIs for native hosts. No credentials or authentication payloads are logged; iOS diagnostics presentation remains a host UI follow-up.
- Added a Diagnostics action to the iOS Controls menu. It presents the GameplaySession log in a safe-area UIKit text view with Copy Log and Close actions; credentials remain protected by the backend redaction policy. Xcode/device behavior remains unverified.
- Added `validate_game_assets(root)`, a non-throwing preflight API returning actionable discovery errors for missing/unsupported GTA SA IDE/IPL/IMG/COL resources. Added a synthetic missing-root regression fixture; launcher/Retry/Return UI wiring remains host-specific.
- First-launch validation is now wired end to end: the Flutter launcher asks the native host for the actionable validation error before opening gameplay, and offers Retry, Import Resources, or Return to Launcher. iOS `ModelPreview` validates selected IDE/IPL/IMG/COL files (including empty/truncated files) before allocating a GameplaySession and logs the failure; invalid startup cannot reach Metal initialization. Android hosts that lack the new optional channel continue to validate during native session creation.
- iOS lifecycle stabilization: GameplaySession now has explicit suspend/resume and memory-warning hooks. The Metal host pauses rendering/audio, resets MobileInput and clamps the next frame clock on inactive; foregrounding resumes safely and attempts one bounded reconnect when the suspended socket was lost. Memory warnings trim nonresident WorldWindow assets and append a diagnostic event. Existing dealloc teardown still cancels downloads, disconnects SA-MP, clears dynamic state, stops audio and releases the transport. Source-level only; Xcode/device lifecycle behavior remains unverified.
- iOS build candidate review at `f97b408`: the inactive workflow remains under `.github/workflows-draft`, uses a manual `workflow_dispatch` on `macos-14`, checks Apple Silicon/Xcode/iPhoneOS SDK, archives once for generic ARM64 iOS, verifies the app Mach-O and uploads IPA/checksum/logs. Runner sources include `mesh_preview_metal.mm`, `graphics_settings_panel.mm`, `resource_transport.mm`, all shared native C++ sources and Swift bridge files; Metal, MetalKit and AVFoundation are linked, deployment target is iOS 15.0, and device families are iPhone/iPad. No configuration defect was found; Xcode/macOS execution and IPA generation remain unverified.

- Metal multi-model fix from 2fa88c4. All world, character, vehicle and water submissions use distinct vertex ranges within a frame slot. The host fits geometry in place, caches the scene water phase and releases slot ownership on the main queue. No protocol or asset changes. Run `node native/tests/metal_submission_test.mjs` from root. Its source checks and 512 synthetic layouts passed in V8. Native tests could not run because the execution workspace was unavailable.
- From 1669a34, shared gameplay now advances remote vehicle poses for on-foot observers. Existing packet 211 seat state drives passenger mesh position and yaw using VehiclePool offsets. On-foot animation meshes are shared by locomotion state instead of reusing the first visible pose for everyone. Fixed resource_transport_test linkage on rebuild. All 12 CTest cases, Node Metal submission checks, Flutter analyze and six Flutter tests passed.
- Vehicle poses after 240859f use optional Aura mappings beside the loaded IFP. For example, place `actor.ifp.actions` beside `actor.ifp` with up to five lines of `role=clip` using exact authorized bank names for driver, passenger, seated, enter and exit. Role clips loop, falling back to seated then idle. The 250 ms entry/exit window blends the optional one-shot with the current and destination mesh. Remote seat clocks survive duplicate sync. Entry notifications wait for movement sync to choose a role. No packet changes.
- World interactions after a17c682. Verified against open.mp 2b4a69dd606dc2f93e98b0f1ffe8801cc01633f5 Shared/NetCode/{checkpoint,object}.hpp and Server/Components/{Checkpoints/dllmain.cpp,Objects/object.hpp}. RPCs 107/37 and 38/39 independently set/clear standard and race markers. Local 3D entry/exit edges go to diagnostics. The server dispatches callbacks from position sync. Fixed malformed marker stride, multi-floor pickup proximity, respawn occupancy and stale session state. MoveObject preserves model identity, advances at commanded speed and moves COL faces with yaw. StopObject freezes, DestroyObject removes geometry and collision.
- Pickup interaction now follows pinned open.mp `Shared/NetCode/pickup.hpp`: entering an active pickup sends RPC 131 with a bounded little-endian int32 ID exactly once until the server recreates or destroys that pickup. Checkpoint enter/leave remains a local edge event because open.mp handles it server-side after position sync and defines no client response RPC. Session reset clears both interaction suppression and checkpoint state. All 12 native suites pass.
- Interior and virtual-world transitions now clear interaction markers, pickup suppression, dynamic objects/collision, remote players and network vehicles before the next streaming update. World geometry continues to filter by IDE/IPL interior. Verified open.mp RPC 156/118 for interior and 48 for virtual world. Repeated transitions are idempotent and tested. Entity-specific virtual-world IDs are not assumed where the protocol does not provide them.
- 0.3DL resource association was completed from the existing verified RPC 179/183 flow. Model metadata is keyed by checksum rather than a single mutable pending request, so simultaneous character/object downloads retain independent IDs, type and expected sizes. URL duplicate suppression now includes checksum, validated DFF/TXD files are atomically installed under their model ID, checksum changes replace the prior cache entry, and RPC 185 is sent only after both validated files are installed. Reconnect/world reset clears metadata, activation and completion masks; custom character/object loaders are invoked without restarting gameplay. Native regression coverage includes model request/result association and unique simultaneous character cache IDs. Platform/device rendering remains unverified.
- Vehicle presentation state now has an authoritative update path separate from pose/physics: repeated stream updates refresh colours, paintjob, damage masks and siren without replacing the synchronized vehicle or resetting interpolation. Bounded helpers expose door/panel/light/tyre damage, siren and brake-light state, and repair clears visual damage for local recovery. No proprietary component names, paintjob textures or sound-bank identifiers were invented; actual component geometry, siren PCM playback and paintjob texture selection remain asset-dependent.
- Added verified open.mp player-state handling from pinned `Shared/NetCode/core.hpp`: RPC 12/13 server position (with optional ground resolution), RPC 15 controllability, RPC 88 special action, and RPC 14/66 health/armour. Position changes reset vehicle occupancy and animation timing; uncontrollable state suppresses local input while preserving server authority; reset restores control/action state. Bounded decoders and malformed fixtures pass all native suites. Skin RPC 153 is decoded at the wire layer but local/remote model assignment still requires a player-ID-aware presentation hook.
- Player appearance is now player-ID aware: verified RPC 153 assigns local skins/custom IDs or updates an existing remote player without resetting its pose, vehicle seat or interpolation. Spawn skin IDs initialize the same state, and reconnect/reset clears them. Verified RPC 87 clears a remote animation state safely; unsupported compressed animation-string payloads remain deferred rather than guessed. Native fixtures cover DL skin framing, malformed payloads and animation clearing.
- Added verified RPC 113 player attachment decoding from open.mp `Shared/NetCode/object.hpp`, including bounded slot/model/bone/transform/scale/colour fields and delete messages. Attachments are registered by player ID and slot, cleared on player removal, world reset and reconnect, and remain asset-independent until a matching model is resident. ApplyPlayerAnimation RPC 86 and text-label compressed strings remain separately deferred because their `WriteCompressedStr` format still lacks a complete compatible decoder in Aura.
- RPC 113 attachments now reach `GameplayWorld::frame()`: resident network models are resolved by model ID, transformed with server offset/rotation/scale, tinted from the supplied ABGR colour, and submitted through the shared preview path for local/remote parents. Movement updates naturally move the anchored geometry; removal and stream/reset cleanup release registry entries. Bone IDs are bounded and preserved, but when no validated HAnim bone transform is available the renderer uses the safe actor-origin offset fallback rather than inventing a mapping.
- Added verified player movement/environment state: RPC 19 facing angle and RPC 90 velocity update the local controller, while RPC 161/169 update shared time/weather state and refresh loaded timecyc lighting. Server velocity is applied on the gameplay thread and reset on disconnect; malformed values are rejected. Gravity, vehicle placement/damage RPCs and attachment bone binding remain limited to separately verified APIs/assets.
- Added verified vehicle state handlers from open.mp `Shared/NetCode/vehicle.hpp`: RPC 159 position, 160 Z-angle, 91 velocity and 106 damage now update existing synchronized vehicle instances without replacing models or interpolation ownership. Existing RPC 70/71 forced entry/exit paths remain seat-aware. Unknown vehicle IDs are ignored safely; malformed payload fixtures pass.
- Server gravity is now integrated through verified PlayerInit field 201: bounded values flow into GameplayController/step_walker and affect jump/fall integration without changing collision ownership. Vehicle position, angle, velocity and damage RPCs are wired to existing network vehicles; unknown IDs are ignored. All native suites pass.
- Vehicle stream-in now replaces an existing network vehicle model/state in place instead of removing and respawning it. This preserves remote player occupancy references and interpolation ownership while standard IDE/IMG/DFF/TXD resolution, handling and Carcols remain on the existing bounded loader path. Missing/corrupt models retain the safe empty-geometry fallback; stream-out still releases the instance and occupants.
- Added `MTA_HANDOFF.md` for the deferred backend transition. It records the reusable session/world/resource/render/physics/audio interfaces, Flutter MTA query/browser status, GPL-3.0 boundary, recommended separate client architecture, mobile replacements for desktop dependencies, authorized-server testing strategy and remaining SA-MP limitations. No MTA implementation was started.
- Initial MTA native milestone: added license-neutral `MtaTransport`/`MtaClientSession` with bounded endpoint/nickname validation, explicit connect/authenticate/resource-loading/spawn/disconnect states, caller-owned challenge authentication and bounded resource manifests. It is fixture-tested and isolated from SA-MP; no MTA wire layout or GPL-3.0 source was imported, and Flutter/gameplay integration plus real-server verification remain pending.
- MTA transport follow-up pinned `mtasa-blue` to `dbd06997a90738adfbfc035be1cc88a012e17fce`. The session now enforces challenge/response bounds, authentication/resource deadlines, timeout failure, transport close and restart cleanup. Upstream CNet/RakNet-derived gameplay framing is GPL-3.0 and desktop-oriented, so no wire code was copied; all 13 native suites pass.
- MTA blocker escalation: pinned source provides only CNet/NetBitStream contracts and client serializers; concrete CNet/RakNet transport, server handshake/auth implementation and desktop platform glue are absent from the selective tree. GPL-3.0 prevents silent import into Aura. Exact missing files and viable GPL-isolated or independently licensed alternatives are documented in MTA_HANDOFF.md.
# 2026-12-16 — General engine stabilization (MTA deferred)

- Tightened `WorldWindow` decoded-asset retention to a single caller-supplied budget. `decoded_bytes()` now reports all retained decoded assets, including non-visible hysteresis entries, so memory diagnostics cannot under-report ownership.
- Reserved bounded preview scene containers from the resident set to reduce repeated vector growth/copying during synthetic world rendering.
- Native CTest: all 13 suites passed in `/tmp/aura-native-build`.
- Flutter checks were unavailable because no `flutter` executable is installed in this workspace.
- MTA connectivity/authentication remains explicitly deferred; no MTA wire or authentication code was changed.
- Environmental rendering consistency (78f9420 follow-up): shared preview lighting now rejects non-finite/out-of-range ambient, directional and fog inputs before scene creation. GLES and Metal preview paths use the same exponential distance fog model and clamp fog contribution, while preserving the existing sloped water-height interpolation. Added a synthetic malformed-lighting regression. Native/Flutter host checks pass; actual GPU blending, depth ordering and device performance remain unverified on Linux.
# Skeletal geometry follow-up — 2026-12-16

- Fixed skinned normal handling for non-uniform bone/parent scaling using an inverse-transpose basis, with singular transforms rejected rather than producing invalid lighting. Added a synthetic scaled-bone regression while preserving quaternion hemisphere-aware crossfades and hierarchical frame resolution.
- Animation import now rejects duplicate key timestamps, preventing zero-duration interpolation and non-finite samples. Existing looping and variable-time sampling behavior is unchanged.
- Native CTest, OpenSA, ASan/UBSan and Flutter checks pass. GPU skinning throughput, backend vertex layouts and device animation output remain unverified on Linux.
# Collision and vehicle stability follow-up — 2026-12-16

- Collision import now drops zero-area triangles after validating transformed coordinates, preventing degenerate faces from polluting spatial indexing or producing unstable normals.
- Kinematic vehicle movement adds distance-bounded sweeps (10 cm maximum per substep) on top of the existing 120 Hz integration; OpenSA vehicle physics remains subdivided at its required 50 Hz tick.
- Native CTest, OpenSA, ASan/UBSan and Flutter checks pass. Device physics feel, GPU collision consumers and live-server vehicle behavior remain unverified.
# Audio/resource streaming follow-up — 2026-12-16

- Corrected `AudioMixer` sample-rate handling: voices now use linear resampling instead of scaling amplitude by the rate ratio, accumulate with saturation, and preserve continuous engine looping across output buffers.
- Existing bounded resource cache and generation-based interrupted-load cleanup remain intact; the 10 cm vehicle sweep adds bounded work proportional to distance and retains finite-input validation.
- Native CTest, OpenSA, ASan/UBSan and Flutter checks pass. Platform audio-device timing and live streaming prioritization remain unverified.

# Multiplayer lifecycle and sync follow-up — 2026-12-19

- Corrected local SA-MP death handling in `GameplaySession`: health updates now apply only to the spawned local player, use the assigned server player ID instead of a hard-coded zero, clear local occupancy/camera/transient movement exactly once on death, and keep the actor stationary until the authoritative spawn RPC arrives. Disconnect/reset restores health, armour and lifecycle state.
- Corrected server packet 207/200/211 dispatch so a local player or local driver is not inserted into the remote-player registry. Remote animation, vehicle and passenger state remains independent while local health/armour is consumed from authoritative broadcasts.
- Completed the existing connected-session codec path for packet 200 and 211 incoming frames and added bounded vehicle/passenger frame encoding for non-legacy sessions. Legacy SA-MP framing remains unchanged.
- Added synthetic regressions for death/respawn cleanup, packet 200/211 codec dispatch and modern sync frame bounds; local-vs-remote movement ownership is guarded by the assigned spawn ID in the session path. Nineteen host native executables passed in this workspace, including gameplay, SA-MP connection, MTA fixture, resource transport and stress tests. No live server, iOS/Android device or Flutter SDK was available for runtime verification.


## Local Android and original asset milestone

- Local full Flutter Android ARM64/x86_64 builds succeeded. Split private imports
  merge transactionally, native gameplay can open the imported directory
  directly, original offline starter vehicles are optional, and the Android
  radar uses recovered original navigation links. Native acceptance exercised
  all three cities and the countryside, original stock character/vehicle
  geometry, offline driving/swimming and a single controlled open.mp connection
  visiting all five route stops. Missing original files are not reconstructed.
- Actual Android debug tests established local SA-MP/open.mp join, spawn,
  synchronization and earlier touchscreen walking. The later navigation
  build established join/spawn/position synchronization and original animated
  character load on the software emulator, but the System UI stalled during
  movement and the capture was black. This must not be treated as complete
  multi-city Android touchscreen or physical-device verification.
- Subsequent source moves radar snapshot and optional 0.3DL resource
  installation off the UI input path, clears controls on lost focus, and
  avoids silent audio playback initialization when private audio assets are
  missing. AOT release-mode local Android split APK build succeeded for both ARM64 and x86_64; both APK signature and 16 KiB alignment checks passed. ARM64 is 21.5 MB, x86_64 is 22.8 MB. Latest Flutter suite passed 32 tests and native CTest passed all 21. Release-mode emulator gameplay retest remains pending.
- Stock MTA admission remains unsupported; the opt-in authenticated Aura
  resource has separate genuine local server acceptance, most recently
  rechecked with two authorized accounts, movement, roster, chat and
  input denial/replay/cleanup plus native companion snapshot decoding. iOS compilation and
  runtime/device validation remain pending.
- Use only authorized private imported assets, keep them out of source control
  and APKs, and do not claim unsupported server compatibility.

## Android controls, world-detail and original vehicle geometry update

- Full optimized Android release-mode split builds remain local test builds, not production signing. No original game assets are bundled or tracked. The private original map imports separately. Native Android emulator with official local open.mp has verified mapped on-foot buttons, vehicle gas/brake/handbrake/horn, and five-stop full original-map movement (not public-server or physical-phone verification).
- Landscape control modes, real supplied icon import, bounded graphics presets, view-aware scenery selection and original-timecyc sky gradient are implemented. World completeness and high-detail physical-device performance are not established.
- Original front/rear seat and wheel dummy placement is used when compatible original DFF frames exist. Genuine wheel template geometry can be reused for empty named wheel dummies and the very-low chassis skipped when the full geometry is present. Missing seated clips do not draw standing peds through visible vehicles. The exact stock steering/entry/exit animation set and component-level vehicle rendering remain incomplete.
- Latest native source tests and existing local real open.mp/MTA companion fixtures are the acceptance path. Stock MTA admission, VAC and iOS device validation remain unimplemented/unverified; never substitute the authorized MTA companion for stock MTA gameplay.
