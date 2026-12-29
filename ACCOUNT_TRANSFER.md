# Aura MP — account-transfer development handoff

**Checkpoint: 2026-12-29.** This file is a public-safe technical handoff for continued development on this repository. Do not treat the project as finished.

## Source and builds

- Development branch: `native/gameplay-controller`. Keep `main` untouched unless the maintainer explicitly asks to merge.
- Verified source commit: [e5410d6](https://github.com/mmkhyd48-png/Aura-mp/commit/e5410d60936cabe99b989b91cfa39f9a46b7259c).
- Build-trigger commit: [b51f080](https://github.com/mmkhyd48-png/Aura-mp/commit/b51f08050f8b75c04154a38814c91f90a4082688), same source tree.
- [Successful GitHub Actions build](https://github.com/mmkhyd48-png/Aura-mp/actions/runs/52534199755): Android and macOS/iOS jobs succeeded. iOS artifact: `AuraMP-iOS-IPA` (artifact ID 18154070638). Rebuild from the source checkpoint if the artifact expires.
- `AuraMP.ipa`: 9,316,993 bytes; SHA-256 `8ef12a48cb9f3f285acee3be0a229e49a6d0b86d6cd6e44d32ad7102ea4ed2b5`. Verified ZIP integrity and ARM64 Mach-O, iOS 15+, bundle `com.auramp.launcher`, version 1.0.0 build 1. No embedded personal mobile provisioning profile. Sign with an authorized method before installing. Physical-device runtime has not been verified.
- Public GitHub Actions standard runners were authorized by the maintainer on Dec 29; do not incur billing.

## Goal

Android ARM64 and iOS/iPadOS ARM64 gameplay runtime with authentic San Andreas world: all three cities, countryside and desert. Keep Flutter launcher, Android GLES/JNI and iOS MetalKit. Use separately imported lawfully obtained game data. Match GTA SA and SA-MP Android control layout. Support SA-MP/open.mp and eventually legitimate native MTA compatibility.

## Implemented and checked

- IMG v2 archives, multi-archive discovery, DFF geometry, frame transforms and atomics, TXD decoding, material and texture linkage, collision and IDE/IPL discovery.
- Shared gameplay session, Android GLES and iOS Metal hosts, movement/ground contact, vehicle entry/driving/exit, touch controls, openSA vehicle physics, timecyc and water.
- Previous private user-asset tests reported all three cities/countryside, 30,483 outdoor placements; 10,016 model IDs; 209 vehicle models; original path regions and animations. Provisional placements need verification. Game assets remain separate and must not be committed here.
- Android SA-MP/open.mp controlled-server join, spawn, chat, dialogs, touch movement, reliable transport ACK/NACK and remote player events. Public-server compatibility and physical device performance remain unverified.
- MTA authorized server resource companion and native event bridge work on controlled tests; this is not ordinary stock MTA player admission. A matching legitimate MTA client protocol/module is still needed. No anti-cheat bypass.
- Apple SDK build now succeeds. First physical iPad test awaits successful signing.

## Immediate next tasks

1. Maintainer received HTTP 502 from the Anisette service while sideloading; try another official server and report exact signing app/build and new error. This alone does not demonstrate an IPA defect. [SideStore troubleshooting](https://docs.sidestore.io/docs/troubleshooting).
2. Install and test on actual iPad. Collect crash logs if any; verify world data imports, rendering, controls, audio, memory usage, and landscape presentation.
3. Test Android ARM64 on device, then actual authorized SA-MP/open.mp connections and movement synchronization.
4. Complete ordinary MTA admission through a supported, legitimate client-compatible implementation, and test authorized servers. Keep fixture results accurately labeled.
5. Verify all cities and countryside, original collision, path/navigation, vehicles, animations and gameplay.

Historical details: see [CODEX_HANDOFF.md](CODEX_HANDOFF.md) and test documentation already in the branch. No third-party game data, account credentials, pairing files or private logs belong in this public repository.
