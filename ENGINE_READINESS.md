# Aura MP Engine Readiness

The audio changes build on `a3e3102` and its documentation follow-up `5817f42` on `native/gameplay-controller`. The development deadline is December 30, 2026. Host results apply to the tested paths only.

| Subsystem | Classification | Evidence / concrete scope | Remaining acceptance criteria |
|---|---|---|---|
| RenderWare/DFF/TXD/IMG parsing | Implemented and host-tested | The `img_archive` and `renderware` cases exercise synthetic archives, scenes, textures, skin and malformed inputs. | Validate larger real-world asset corpus without exceeding memory budgets. |
| Shared sky, lighting and fog model | Implemented and host-tested | Environment/time-cycle interpolation and malformed-lighting rejection are covered by native fixtures; GLES/Metal shaders use the aligned exponential fog model. | Confirm visual parity, blending and precision on physical GLES/Metal devices. |
| Water height/geometry | Implemented and host-tested | Sloped polygon interpolation, finite-data checks and water phase are covered synthetically. | Device verification of transparency ordering, animated geometry and GPU depth behavior. |
| Skeletal hierarchy and animation | Implemented and host-tested | Parent-world resolution, quaternion hemisphere crossfade, looping, duplicate-key rejection, skin index validation and inverse-transpose normals are covered by synthetic tests. | Verify GPU skinning precision/performance and mobile runtime output. |
| Collision and walker physics | Implemented and host-tested | Spatial indexing, uneven slopes, degenerate-face filtering, dynamic transforms, bounded walker substeps and finite-input validation pass native/sanitizer tests. | Validate feel and edge cases against device frame pacing and streamed live geometry. |
| Vehicle physics/suspension | Partially implemented | OpenSA solver is retained with 50 Hz subdivision; kinematic fallback uses distance-bounded 10 cm sweeps. | Physical suspension behavior, wheel contact and live vehicle synchronization require device/live-server verification. |
| Sound effects and cache | Implemented and host-tested | `audio_playback` loads individual PCM clips, reuses them with the pack offline, evicts least recently used idle clips and exercises memory warnings, truncated data and catalog replacement. | Profile memory pressure with device audio active. The default 16 MiB and 128-entry limits cover retained PCM. Transient reads, metadata and compressed tracks are separate. |
| PCM mixer | Implemented and host-tested | `audio_mixer` checks linear upsampling, continuous looping, cancellation of loud voices before final saturation and both int16 limits. | Measure callback timing and output levels on devices. |
| Incremental Vorbis playback | Implemented and host-tested | `audio_track` opens a generated stereo tone, verifies consecutive reads across failed track selection, restarts at frame zero and releases playback on catalog replacement. | The decoder reads PCM incrementally while retaining the compressed track in memory. Verify longer tracks and device routing. |
| Shared radio and effects output | Partially implemented | `GameplaySession` exposes separate interleaved radio and mono effects reads. The iOS source node pulls only mixed effects. | Combine different channel counts and rates at a requested output format and verify simultaneous playback with synthetic tones before testing hardware. |
| Resource transport | Implemented and host-tested | Deterministic transfer tests cover Range resume, invalid ranges, cancellation, retries, checksum failure and concurrent isolation. | Validate platform filesystem permissions and real server/CDN behavior. |
| World/resource cache | Implemented and host-tested | Decoded-byte budget includes retained assets; bounded resident/cache eviction and generation-based interrupted-load cleanup are covered in native fixtures. | Profile allocator overhead and eviction quality on target devices. |
| Flutter launcher/UI | Implemented and host-tested | Analysis is clean and 17 Flutter tests pass, including the guard against routing MTA to the SA-MP channel. | Run on Android/iOS devices for accessibility, safe areas, lifecycle and input behavior. |
| SA-MP protocol/session | Partially implemented | Host codecs and state integration are tested; multiplayer connectivity remains intentionally deferred. | Authorized-server interoperability and network timing verification. |
| Multi Theft Auto (MTA) native integration | Partially implemented | `mta_session` exercises `GameplaySession` with synthetic transports, verified resource staging, local spawn, dimension and interior filtering, remote player interpolation, timeout, restart and disconnect. | Implement persistent installation and additional decoded entity types. Verify mobile host lifecycle. |
| MTA server resource connection | Implemented and host-tested | The official MTA 1.6 server ran the Lua resource and authenticated the Flutter client over loopback HTTP and local HTTPS. Two accounts received live updates. Denial, expiry, stale requests and reconnect passed. | The operator must install the resource, configure scoped accounts and provide HTTPS. Verify mobile lifecycle and remote deployments. |
| MTA player connection | Missing functionality | The native gameplay transport exists only as a test adapter. The web session does not create a player. | Supply a compatible mobile networking implementation, decode real events and verify player admission and reconnect with authorized providers. |
| MTA authentication and anti-cheat | Partially implemented | The session requires separate login and integrity approvals. Synthetic tests cover missing, denied, stale and revoked decisions. | Integrate authorized authentication and integrity providers. Verify successful admission and rejection against a real server. |
| MTA outgoing synchronization | Partially implemented | Host tests capture on-foot, driver and passenger movement, velocity, short input events, seat changes, suspension and send failures. | Encode and transmit movement with a compatible transport and compare with server observations. |
| MTA Lua resource execution | Partially implemented | Optional Lua 5.4 startup executes verified synthetic text once, dispatches a resource-start event and returns local chat output. Tests cover errors, capability limits and disabled builds. | Add persistent events and compatible bindings, establish trust for scripts and verify device lifecycle. |
| Android/iOS native rendering | Blocked by platform tooling; requires physical-device verification | Linux host cannot compile/run UIKit/Metal or Android GPU paths. | macOS/Xcode, Android SDK/device, GPU captures and lifecycle testing. |
| APK/IPA compilation | Blocked by platform tooling | Explicitly deferred; no paid CI or hosted build services used. | Target platform toolchains and signing configuration. |

## Test evidence

- Native Debug and ASan/UBSan each passed 16/16 CTest cases with the optional tone. The default suite has 15 cases.
- Both full runs enabled Lua 5.4.8. The sanitizer run included an instrumented Lua library. The separate default Lua-disabled build passed the targeted `mta_session` test. See [MTA_HANDOFF.md](MTA_HANDOFF.md) for the host configuration.
- All four OpenSA Makefile tests passed. The mixer case also runs under CTest.
- Flutter analysis was clean and 17/17 tests passed. The separate [live test](tool/mta_live_test.dart) passed against MTA v1.6-release-24159. See [server setup](mta/README.md).

To reproduce the optional track case from the repository root with FFmpeg, libvorbis and CMake available, use a fresh build directory.

```sh
audio_build=$(mktemp -d)
ffmpeg -v error -f lavfi -i sine=frequency=440:sample_rate=22050:duration=0.1 -ac 2 -c:a libvorbis "$audio_build/tone.ogg"
cmake -S native -B "$audio_build" -DCMAKE_BUILD_TYPE=Debug -DBUILD_TESTING=ON -DAURA_TEST_OGG="$audio_build/tone.ogg"
cmake --build "$audio_build" --parallel 2
ctest --test-dir "$audio_build" --output-on-failure
```

## Remaining actionable independent engine work

Audio routing is still independently testable. A shared output path must preserve the existing raw track API and mix effects without consuming track frames twice. A synthetic stereo tone plus a mono impulse can check channel balance, sample timing, clipping and continuity across different callback sizes.

## Explicit blockers and acceptance criteria

1. GPU rendering, GPU skinning, audio-device timing and mobile UI lifecycle need physical Android/iOS verification.
2. APK/IPA builds need their platform SDKs, signing setup and target-device checks; they remain deferred.
3. SA-MP live connectivity and MTA player admission require authorized gameplay tests. The local MTA resource test covers web sessions only.
4. Completion means the above acceptance checks pass on target hardware/authorized fixtures; host regression success alone is insufficient.
