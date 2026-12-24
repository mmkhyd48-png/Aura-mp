# Changelog

All notable changes to **Aura MP** are documented in this file.
Format follows [Keep a Changelog](https://keepachangelog.com/).

## Unreleased

Branch: `native/gameplay-controller` (base commit `869ba9f`)

### Embedded MTA companion view (2026-12-25)

- Connect the separately authorized companion HTTP snapshots to an optional Android GLES and iOS MetalKit native view, with normalized joystick direction and a map fallback.
- Verify shared row decoder, Flutter platform-channel contract, Android JNI exports, and local Android Java/Kotlin compilation. iOS device/Xcode verification and stock MTA compatibility remain outstanding.

### MTA opt-in companion integration (2026-12-25)

- Add the operator-installed `aura_world` resource: real server-owned ped movement, actor roster and isolated chat on an officially released MTA server.
- Add a labeled Flutter companion map, dedicated HTTPS client, bounded snapshots and lease cleanup, plus a separate shared native authoritative-view adapter.
- Verify real server behavior from Python and Dart clients, 27 Flutter tests, 20 native tests and ARM64 NDK native library. Ordinary stock MTA player admission and native 3D mobile host wiring remain unavailable.

### SA-MP protocol fixes (2026-12-24)

- Decode real legacy RakNet compressed dialog and 3D-label strings with the exact RPC length; support pre-spawn dialog replies on established sessions.
- Fix RPC 93 server client-message wire order and player textdraw pool offset; retain global/player 3D label metadata in shared session state.
- Verify two clients against official local open.mp: full dialog reply confirmation, text labels, chat, on-foot and vehicle synchronization. Physical mobile rendering remains unverified.

### Fixed (2026-12-24)

- Restore local Android NDK ARM64 compilation and fix a C++17 capture portability warning. Native Android library linked successfully; no app packaging or device run.

- Restore native build workspace and replace the AURA fixture's misleading FNV authentication tag with HMAC-SHA-256; reject weak keys, stale frames, invalid acknowledgements, overflowing movement and non-loopback endpoints.
- Bound manifest diagnostics and test wrong-key rejection, independent known-answer authentication and replay refusal. The test-only AURA protocol is now version 2 and is not official MTA Blue.
- Add missing MTA socket, codec, provider and HMAC translation units to the iOS Runner source phase. Native iOS compilation and device testing remain outstanding.

### Status Matrix

| Area | Status | Notes |
| --- | --- | --- |
| SA-MP / open.mp engine & sync | Implemented | Live-server timing & `StringCompressor` still pending |
| Android ARM64 build | CI configured | Release APK build via GitHub Actions (`build-mobile.yml`) |
| iOS Metal / ARM64 build | Blocker fixed | Moved Obj-C declarations to global scope in `resource_transport.mm` |
| MTA backend | Foundation only | Requires independently verified `MtaWireCodec` for MTA Blue |

### Added

#### Engine & assets
- Shared Flutter/native gameplay architecture for Android and iOS.
- Bounded IDE, IPL, IMG, COL, DFF and TXD discovery/loading.
- Multi-IMG archive discovery, `handling.cfg`, Timecyc and WaterDat parsing.
- World streaming, LOD handling, collision indexing and memory budgets.
- Dynamic object rendering, movement, rotation, removal and collision cleanup.
- Custom DFF/TXD resource downloading, validation, atomic installation and caching.
- Custom character/skin activation and cache isolation support.

#### Rendering, physics & audio
- Android GLES and iOS Metal renderer foundations with persistent triple-buffered frame-buffer ownership.
- Water geometry, lighting, fog, sky/weather state and render-scale support.
- Graphics presets, draw distance and 30/60 FPS settings with persistence.
- openSA vehicle physics and handling integration.
- Skeletal/HAnim/IFP animation blending and locomotion transitions.
- Vehicle entry, exit, driver/passenger seating and interpolation.
- Audio mixing, resampling, looping and lifecycle cleanup.

#### SA-MP / open.mp gameplay
- RakNet offline handshake, connected session, login, ACK/NACK, retransmission, chat and player streaming.
- Player movement/state, health, armour, skin, animation and attachment handling.
- Vehicles, occupancy, passengers, position/rotation/velocity, damage and siren state.
- Synchronized world objects, checkpoints, race checkpoints, pickups and map icons.
- Interior/virtual-world filtering, spawn/respawn cleanup, reconnect handling, camera overrides and spectating.
- Bounded 0.3DL resource metadata/download/cache handling.

#### Launcher, diagnostics & MTA foundation
- Server selection, first-launch resource validation, retry/import/return-to-launcher recovery flows.
- Bounded diagnostic logging (engine, resource, Metal, multiplayer, spawning, memory warnings, disconnects).
- Resumable downloads, retries, cancellation, size/checksum validation and rollback.
- Valrise `requiresVac` metadata and configurable official-client package checks.
- Separate MTA backend boundary, session interfaces, resource staging/validation and bounded nonblocking IPv4/IPv6 UDP `MtaSocketTransport`.
- Synthetic loopback MTA transport tests (challenge, auth decisions, spawning, movement, disconnect).

### Fixed

- **iOS build blocker (`native/platform/ios/resource_transport.mm`):**
  - Moved `@interface`/`@implementation AuraResourceDownload` out of the anonymous C++ namespace to global scope (fixes Xcode `Objective-C declarations may only appear in global scope`).
  - Replaced invalid `__weak` qualifier on C++ class `IosResourceTransport*` with a `std::shared_ptr<std::atomic<bool>>` alive flag.
  - Fixed moved-from `completion` callback invocation by retrieving and erasing the stored callback in `finish()`.

### Known Issues & Open Blockers

- **MTA wire compatibility:** `MtaWireCodec` for MTA Blue `netc` framing, handshake, BitStream/reliability and auth/integrity is pending. No anti-cheat bypass or incompatible GPL/AGPL code is included.
- **MTA real-server validation:** Login, spawn, chat, movement, resources and Lua events not yet verified against an authorized MTA server.
- **SA-MP compressed strings:** 3D text labels and compressed `ApplyPlayerAnimation` strings await a RakNet Huffman `StringCompressor` integration.
- **Live-server & device validation:** Physical Android (ARM64) and iOS (iPad/iPhone) testing for Metal/GLES output, audio routing, touch controls, memory pressure and suspend/resume is still pending.
- **Asset-dependent features:** Vehicle paintjobs, component visibility, damage geometry, siren audio mappings and exact per-model passenger seating remain to be verified with lawful assets.
