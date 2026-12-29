# Aura MP — MTA transition handoff

## Native decoded event bridge (2026-12-29)

The independently implemented socket host now carries typed resource manifests,
local spawn records and full player rosters from a compatible codec through
`MtaClientSession` into `GameplaySession` / `MtaWorldPlayers`. A generic
undecoded payload cannot invoke the authentication responder. The session
emits one optional adapter-encoded resource-readiness message only after an
explicit manifest (including an empty one) and verification of every requested
resource. A decoded spawn must follow both security approvals and that
readiness step; rosters must follow spawn. Invalid ordering, duplicate
manifests, invalid rosters and malformed codec events fail closed. The socket
host now enforces aggregate event/byte limits per pump and preserves its
bounded disconnect diagnostics. Authentication deadlines are checked before
consuming queued approvals.

The new API is `MtaTransport::connect_gameplay(..., GameplayCallbacks)`,
`MtaWireEvent::{manifest,spawn,roster}` and optional
`MtaWireCodec::encode_resources_ready`. Existing injected adapters retain
their earlier connect/readiness behavior. An authorized adapter must emit
typed normalized events and handle its real protocol's security, reliable
transport, download-origin trust and readiness packet rules. None of these
types describe actual MTA packet IDs or implement the closed `netc` transport.

Stock MTA remains **blocked**, not joined. The [official fork guidance](https://wiki.multitheftauto.com/wiki/Forks)
states that the netcode and AC modules are closed and must match the actual
MTA source revision. The [upstream installer](https://github.com/multitheftauto/mtasa-blue/blob/master/utils/buildactions/install_data.lua)
publishes `netc.dll` for Windows clients; its ARM64 Linux `net_arm64.so` is
the server module, not Android/iOS client netcode. The separate Android
[port attempt #2256](https://github.com/multitheftauto/mtasa-blue/issues/2256)
was closed as not planned after its author reported inability to connect to
PC servers. It is not evidence of a drop-in compatible client. This milestone
does not install those modules, alter anti-cheat, run a real MTA admission,
or expose a new native MTA join button. The existing opt-in companion path
is unchanged. For ordinary admission, a legitimately licensed supported
mobile client network implementation plus authorized authentication/integrity
providers and isolated operator-controlled server validation are still needed.
Before enabling ordinary MTA launch, the acceptance test must use a matching
unmodified server's admission lifecycle, with its security requirements
enabled. Verify server-visible native player join and spawn events and
authoritative player elements (not companion peds), verified resource
downloads, movement observed by the server and another native player, denial
of invalid login/integrity, normal disconnect, and reconnect. Device runs
must prove the same path through Android/iOS gameplay, not only a host fixture.
Do not change server security policy to get a passing test.

## AURA fixture protocol v2 (2026-12-24)

The two recent commits (`a8ece15`, `ad63194`) add an independent custom wire format and local UDP test peer. This is not the MTA Blue protocol. The fixture now requires numeric loopback, a 32–1024 byte shared key and HMAC-SHA-256 over the ASCII domain `Aura-MTA-auth-v2`, little-endian 32-bit nickname length and nickname bytes, then little-endian 32-bit challenge length and bytes. Version 1 is incompatible and rejected. The fixture server should use a fresh single-use challenge outside deterministic tests. Replay/ack validation fails closed; there is no retransmission, authenticated server transport, or network deployment support. Manifest CRC32 is diagnostic only; the real content verifier and authorized integrity provider remain separate. The test invokes resource readiness/spawn directly, not from a real MTA network event. The earlier official MTA web session remains independently supported.

## Live MTA server connection

Flutter connects to participating Multi Theft Auto (MTA) servers through the [aura_link resource](mta/README.md). The official Linux MTA server v1.6-release-24159 authenticated dedicated web accounts, maintained simultaneous connections, expired dropped sessions and rejected stale messages. The client passed both HTTP loopback and local HTTPS proxy tests. The server resource uses MTA's own Lua environment. It works independently of the optional native startup VM below.

## Native gameplay

The native integration path runs from an injected adapter to `GameplaySession` and `GameplayWorld`. Host tests exercise decoded events and synthetic resources. `MtaSocketTransport` now supplies a real, bounded connected-UDP host and `MtaClientSession::tick()` calls its `pump()` on the session thread. Packet construction and decoding remain supplied by `MtaWireCodec`; Aura does not guess the MTA wire handshake or silently accept a server. Joining as a player still requires a verified codec plus the server's legitimate authentication and integrity providers. Web authorization never supplies native login or anti-cheat decisions.

## Host integration

1. `GameplaySession::start_mta` takes a session transport, a resource transport, a content verifier and a challenge responder. The host owns the choice of compatible adapter. SA-MP and MTA cannot run together in one session.
2. `MtaTransport::connect_gameplay` receives the nickname, typed gameplay callbacks, challenge/security callbacks and closure on the session thread. Legacy injected adapters still implement `connect`. The former `authenticated()` entry point is removed. After a challenge response the adapter must deliver both `login_accepted` and `integrity_accepted` for the current challenge. Another challenge clears previous decisions. Either denial closes the session even after spawn. The synthetic transport only models these decisions. A production adapter must obtain them from the actual providers.
3. Supply a decoded manifest event after both approvals, even when empty (legacy injected adapters can still call `resource_manifest()`). The adapter supplies trusted download URLs. Aura accepts up to 4,096 unique names and 64 MiB of nonempty payloads in aggregate. One fetch runs at a time. The completion reads the temporary file and checks actual size and content with the supplied verifier. The transport owns cleanup of that file. The session exposes in-memory bytes by manifest index only after all checks pass.
4. The host drives `GameplaySession::tick` on the session thread. Authentication has a 10-second deadline. Resource loading allows 30 seconds between progress events. Emit typed spawn only after resource readiness and server spawn approval, then typed complete decoded rosters in engine coordinates, radians and normalized IDs. Legacy adapters can still call `spawned(local)` and `update_players` directly after those gates. Aura handles interior and dimension filtering, interpolation and removal of absent players.
5. After spawn, implement `MtaTransport::send_movement` to consume local position, estimated velocity, yaw in radians, controls and vehicle/seat state. Aura sends a fresh baseline on spawn and seat changes, then samples after at least 50 ms of simulated time. Long frames produce at most one update. The adapter owns encoding, delivery and server acknowledgments. A failed send closes the session.
6. Close, timeout and explicit disconnect detach outstanding callbacks and release session resources. Call `disconnect_mta()` before selecting a new backend. Any pointer obtained from `mta_session()` expires at teardown.

The `mta_session` CTest case exercises this path without sockets; `mta_socket_transport` exercises typed events with host gameplay through a separate local fixture. CRC32 is a fixture choice only. The Flutter launcher keeps MTA browsing available and rejects attempts to route MTA gameplay through the SA-MP channel.

## Optional Lua startup

Configure with `-DAURA_MTA_LUA=ON` and Lua 5.4 development files. For a standalone [Lua 5.4.8](https://www.lua.org/ftp/) build set `LUA_SRC` to its compiled `src` directory and run from the repository root.

```sh
cmake -S native -B build/mta -DBUILD_TESTING=ON -DAURA_MTA_LUA=ON \
  -DLUA_INCLUDE_DIR="$LUA_SRC" -DLUA_LIBRARY="$LUA_SRC/liblua.a"
cmake --build build/mta --target mta_session_test
ctest --test-dir build/mta -R mta_session --output-on-failure
```

The default build returns `unavailable`. With Lua enabled, the host must explicitly call `run_client_script(index)` on a verified entry marked `client_script`. Only run reviewed fixtures. A checksum alone cannot establish trust. Each entry gets one attempt per session. A fresh VM executes text and dispatches up to 16 handlers registered for `onClientResourceStart` on `resourceRoot`. The bindings include `source`, `localPlayer`, `getResourceName`, `getPlayerName` and `outputChatBox`. Successful execution returns up to 16 local messages of 256 bytes each. Errors discard all output.

Limits are 64 KiB of source, 1 MiB of Lua allocations and a 50,000 instruction hook. No standard libraries or bytecode are enabled. The VM closes immediately after startup. Persistent event processing, full MTA Lua compatibility, device integration and security review for untrusted scripts remain open.

## Shared architecture

- `GameplaySession` owns the authoritative gameplay lifecycle, resource transport, diagnostics, SA-MP session and cleanup.
- `GameplayWorld` owns streaming, collision, camera, entities, attachments, vehicles, checkpoints, pickups, HUD state and renderer-facing `PreviewScene` submissions.
- `WorldWindow`/`GameplayFiles` resolve IDE, IMG, DFF, TXD and COL assets with bounded streaming and cache budgets.
- RenderWare readers (`renderware.hpp`), shared scene batches and the iOS Metal/Android GLES hosts are backend-neutral consumers.
- `GroundCollision`, `VehiclePool`, `GameplayController`, animation/skinning and traffic components are reusable physics/gameplay interfaces.
- `ResourceTransport` is the asynchronous HTTP boundary. It validates size/CRC before atomic installation and rejects stale session callbacks.
- `AudioMixer` exposes PCM mixing independent of Android AudioTrack or iOS AVAudioEngine output.

## Existing launcher/query functionality

The launcher uses `lib/query.dart` for ASE queries and `lib/mta_connection.dart` for the dedicated resource connection. `lib/launch.dart` continues to reject attempts to route MTA gameplay to the SA-MP channel.

## Recommended separate backend

`MtaClientSession` now exists beside `SampClientSession` with an injected `MtaTransport`. It validates endpoint/nickname bounds and provides explicit connecting, authenticating, resource-loading, spawned, failed and disconnect states. Challenge bytes are passed to a caller-supplied authenticator and never interpreted as guessed MTA wire data. The backend should next expose:

1. UDP/TCP connection lifecycle, challenge/authentication and anti-cheat-required handshake.
2. Reliable packet channels, sequence/ack handling and server disconnect reasons.
3. Wire manifest decoding, approved download origin policy and persistent resource installation.
4. Wire encoding and delivery of outgoing local movement, plus non-player entity synchronization.
5. Chat, HUD, camera, interiors, vehicles and streamed objects.
6. Persistent resource state, additional compatible Lua bindings and stop events after a trust and isolation review.

The backend must never bypass authentication, anti-cheat or resource verification. Keep protocol parsing separate from gameplay presentation and add malformed-packet fixtures for every message.

The native integration enforces 4 KiB challenge and response bounds. A compatible adapter must still supply actual authentication, handshake and event decoding before enabling mobile gameplay launch.

## Wire-compatibility escalation

Upstream [CCore.cpp](https://github.com/multitheftauto/mtasa-blue/blob/master/Client/core/CCore.cpp) loads a separate `netc` module and initializes its interface. [CNet.h](https://github.com/multitheftauto/mtasa-blue/blob/master/Client/sdk/net/CNet.h) describes the contract. The workspace lacks a mobile-compatible implementation and authorized login and integrity providers. Once available, verify player admission, denial, outgoing movement, resource behavior and reconnect against an isolated server.

The pinned sparse tree exposes only the `CNet`/`NetBitStreamInterface` contracts (`Client/sdk/net/CNet.h`, `Shared/sdk/net/bitstream.h`, `Shared/sdk/net/Packets.h`, `Shared/sdk/net/rpc_enums.h`) and client serializers in `Client/mods/deathmatch/logic/CNetAPI.cpp`. It does not contain the concrete CNet implementation, RakNet library/build target, server handshake/auth counterpart, or platform socket/crypto glue. The upstream root is GPL-3.0. Attempted selective retrieval and generic RakNet substitution cannot provide verified MTA mobile compatibility. Viable escalation is explicit approval for a separate GPL backend with complete corresponding source, or an independently licensed MTA protocol/transport implementation plus authorized fixtures.

### Current source-level transport status

`native/include/aura/mta_socket_transport.hpp` and `native/src/mta_socket_transport.cpp` close the platform-socket gap without importing MTA code. The adapter resolves IPv4/IPv6 UDP endpoints, uses a nonblocking connected socket, bounds each datagram to 65,507 bytes and each pump to 32 datagrams/128 decoded events, serializes callbacks on the caller's session thread, and closes cleanly on malformed input, callback exceptions, peer close or reconnect. `MtaClientSession::last_error()` now exposes only bounded, sanitized stage diagnostics (connect, challenge, authentication, integrity, resource, timeout or disconnect). Existing injected transports remain source-compatible because `MtaTransport::pump()` and `error()` have no-op defaults. A codec is still mandatory: `MtaWireCodec::begin`, `encode_client`, `encode_movement` and `decode` are the only place where a verified server wire layout may be implemented. This prevents a raw UDP socket from being mistaken for an authenticated MTA client.

The public `samuk190/mta-sa-neon-android` tree was inspected as a research reference only. It is AGPL-3.0 and describes a **Neon/San Andreas Online** protocol, not proof of classic MTA Blue interoperability. Its source is not copied, linked or compiled into Aura. The official MTA Blue tree remains GPL-3.0-or-later and still lacks the concrete `netc` implementation in the pinned checkout. A separately licensed, independently implemented codec and an authorized test server are therefore still required before claiming MTA gameplay connectivity.

## Official references and licensing

Primary reference: https://github.com/multitheftauto/mtasa-blue at pinned revision `dbd06997a90738adfbfc035be1cc88a012e17fce`. Selective inspection confirms the client uses `CNet`/`NetBitStreamInterface` and RakNet-derived packet/reliability layers, with gameplay serialization in `Client/mods/deathmatch/logic/CNetAPI.*`. MTA blue is GPL-3.0-or-later; do not copy GPL implementation into Aura or change Aura's license without explicit approval. Prefer independently implemented protocol code from public specifications or separately licensed components. Record SPDX/license notices for every reused file.

Desktop-only MTA dependencies commonly include Win32/D3D9, DirectInput, Windows audio, desktop file APIs and the full desktop Lua/CEF stack. Replace them with Aura interfaces: Metal/GLES render batches, `MobileInput`, `AudioMixer`, `ResourceTransport`, bounded native file APIs and a mobile Lua embedding layer. Do not port desktop renderer/window code wholesale.

## Testing plan

- Run host protocol unit tests with synthetic packets: handshake/auth failure, reconnect, resource manifest, checksum failure, malformed synchronization and teardown.
- Use an authorized local MTA server fixture for challenge/authentication, resource download, spawn, movement, chat, vehicle and reconnect.
- Compare server-authoritative state against `GameplayWorld` snapshots; assert no stale entities after disconnect.
- Run all native CTest suites, Flutter analyze/tests, sanitizers and bounded resource/memory stress fixtures.
- Device verification (iPad/iOS) is required for Metal, touch, audio and Lua execution; Linux cannot claim IPA/runtime success.

## Remaining SA-MP limitations

- Compressed ApplyPlayerAnimation RPC 86 and 3D text-label strings remain deferred until a complete compatible decoder/fixture is available.
- Exact HAnim attachment placement is a safe actor-origin fallback when no validated bone binding exists.
- Vehicle component visibility, paintjob texture mapping and siren PCM identifiers remain asset-dependent.
- MTA live gameplay remains unavailable. Flutter supports queries, browsing and authenticated resource sessions.

## Opt-in server companion path (2026-12-25)

An independently implemented `aura_world` resource now creates actual
server-owned peds on authorized MTA servers and exposes narrow, bounded
movement/roster/chat over the official Resource Web Access interface.
Flutter has a separate **Aura World companion** route and a strict HTTPS
client for this API. This intentionally does not drive the official
MTA admission logic or report any native players as connected. The
sandbox is flat, restricted to a reserved dimension, and requires an
operator-installed resource and dedicated ACL. See [setup and live
tests](mta/README.md#optional-aura-world-companion-sandbox). The shared native `MtaCompanionGameplay` adapter accepts strictly bounded
authoritative snapshots, interpolates remote actors without extrapolation,
and exposes normalized native joystick direction. It has a tested
`GameplaySession` entry point independent of SA-MP and native MTA
admission. Android/iOS host wiring was then a future companion milestone (now source-wired below); physical 3D execution remains unverified.
Standard MTA Blue still requires authorized mobile netcode and security
providers.


## Companion mobile view bridge (2026-12-25)

The separate companion screen can now request a local 3D renderer when
the launcher has an imported game directory. Dart
`MtaCompanionViewController` re-bases the first verified server sequence,
sends a bounded six-number row per actor, and polls normalized native
direction. Android has an embedded hybrid-composition `GameplayView`,
a registered Java factory and compiled JNI entry points. iOS has a
registered UIKit platform view factory and Objective-C++ MetalKit
adapter wired through the existing Runner sources. The native companion
mode does not use the SA-MP HUD, audio session, server resource transport,
or player admission. On a renderer error the Dart screen falls back to
the map without closing its legitimate resource link.

Android Java/Kotlin source compilation against Android API 36 and the
Flutter 3.50.4 engine jar, native ARM64 linking, Flutter analyzer and the
host/sanitizer suites passed. iOS was source-checked only (no Xcode).
Device rendering, camera/joystick responsiveness, lifecycle and real
authorized game assets still need physical Android/iOS tests. The
resource is not a substitute for stock MTA Blue player admission.
