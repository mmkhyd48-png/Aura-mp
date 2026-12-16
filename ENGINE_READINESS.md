# Aura MP Engine Readiness

Assessment at commit `a3e3102` on `native/gameplay-controller`, with the December 30, 2026 development deadline in view. This matrix describes observed implementation and test evidence; passing host tests do not imply device or live-server readiness.

| Subsystem | Classification | Evidence / concrete scope | Remaining acceptance criteria |
|---|---|---|---|
| RenderWare/DFF/TXD/IMG parsing | Implemented and host-tested | Synthetic archive, scene, texture, skin and malformed-input fixtures; 13 native CTest suites pass. | Validate larger real-world asset corpus without exceeding memory budgets. |
| Shared sky, lighting and fog model | Implemented and host-tested | Environment/time-cycle interpolation and malformed-lighting rejection are covered by native fixtures; GLES/Metal shaders use the aligned exponential fog model. | Confirm visual parity, blending and precision on physical GLES/Metal devices. |
| Water height/geometry | Implemented and host-tested | Sloped polygon interpolation, finite-data checks and water phase are covered synthetically. | Device verification of transparency ordering, animated geometry and GPU depth behavior. |
| Skeletal hierarchy and animation | Implemented and host-tested | Parent-world resolution, quaternion hemisphere crossfade, looping, duplicate-key rejection, skin index validation and inverse-transpose normals are covered by synthetic tests. | Verify GPU skinning precision/performance and mobile runtime output. |
| Collision and walker physics | Implemented and host-tested | Spatial indexing, uneven slopes, degenerate-face filtering, dynamic transforms, bounded walker substeps and finite-input validation pass native/sanitizer tests. | Validate feel and edge cases against device frame pacing and streamed live geometry. |
| Vehicle physics/suspension | Partially implemented | OpenSA solver is retained with 50 Hz subdivision; kinematic fallback uses distance-bounded 10 cm sweeps. | Physical suspension behavior, wheel contact and live vehicle synchronization require device/live-server verification. |
| Audio bank/mixer | Implemented and host-tested | Synthetic OpenSA audio fixtures plus mixer tests cover lifecycle clearing, clipping saturation, linear sample-rate conversion and continuous looping. | Verify platform mixer latency, device clocks and decoder integration. |
| Resource transport | Implemented and host-tested | Deterministic transfer tests cover Range resume, invalid ranges, cancellation, retries, checksum failure and concurrent isolation. | Validate platform filesystem permissions and real server/CDN behavior. |
| World/resource cache | Implemented and host-tested | Decoded-byte budget includes retained assets; bounded resident/cache eviction and generation-based interrupted-load cleanup are covered in native fixtures. | Profile allocator overhead and eviction quality on target devices. |
| Flutter launcher/UI | Implemented and host-tested | `flutter analyze` and 12 widget tests pass, including loading/error/recovery and transfer states. | Run on Android/iOS devices for accessibility, safe areas, lifecycle and input behavior. |
| SA-MP protocol/session | Partially implemented | Host codecs and state integration are tested; multiplayer connectivity remains intentionally deferred. | Authorized-server interoperability and network timing verification. |
| MTA backend | Missing functionality | Session boundary/state machine exists, but authoritative gameplay framing/authentication/resource transport is not implemented. | Obtain compatible protocol/licensing inputs and implement against an authorized fixture. |
| Android/iOS native rendering | Blocked by platform tooling; requires physical-device verification | Linux host cannot compile/run UIKit/Metal or Android GPU paths. | macOS/Xcode, Android SDK/device, GPU captures and lifecycle testing. |
| APK/IPA compilation | Blocked by platform tooling | Explicitly deferred; no paid CI or hosted build services used. | Target platform toolchains and signing configuration. |

## Test evidence

- Native CTest: 13/13 passing in the restored CMake 3.31.6 environment.
- OpenSA Makefile tests: 4/4 passing.
- ASan/UBSan CTest: 13/13 passing.
- Flutter analyze: no issues.
- Flutter tests: 12/12 passing.
- Tests use synthetic assets/fixtures; no multiplayer server, proprietary game assets or external service was required.

## Remaining actionable independent engine work

No additional independent, synthetic-testable engine defect was identified in this assessment beyond the implemented rendering, animation, collision, audio, cache and transfer paths. Feature-first development is therefore blocked on platform/device validation, authorized multiplayer interoperability, and the incomplete MTA backend; these cannot be responsibly completed from the current Linux/tooling scope without new platform or protocol authority.

## Explicit blockers and acceptance criteria

1. GPU rendering, GPU skinning, audio-device timing and mobile UI lifecycle need physical Android/iOS verification.
2. APK/IPA builds need their platform SDKs, signing setup and target-device checks; they remain deferred.
3. SA-MP live connectivity and MTA wire compatibility need authorized server fixtures. No speculative protocol implementation is accepted.
4. Completion means the above acceptance checks pass on target hardware/authorized fixtures; host regression success alone is insufficient.
