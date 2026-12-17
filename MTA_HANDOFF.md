# Aura MP — MTA transition handoff

Multi Theft Auto (MTA) now has a native integration path from an injected adapter to `GameplaySession` and `GameplayWorld`. Host tests exercise decoded events and synthetic resources. Live connections remain deferred. The project does not ship an MTA wire transport.

## Host integration

1. `GameplaySession::start_mta` takes a session transport, a resource transport, a content verifier and a challenge responder. The host owns the choice of compatible adapter. SA-MP and MTA cannot run together in one session.
2. The transport delivers challenge bytes and close notifications on the session thread. After the adapter confirms authentication, it calls `authenticated()` and supplies an explicit decoded `resource_manifest()`, even when the list is empty. No wire packet numbers, checksum algorithm or URL construction are inferred.
3. The adapter supplies trusted download URLs. Aura accepts up to 4,096 unique names and 64 MiB of nonempty payloads in aggregate. One fetch runs at a time. The completion reads the temporary file and checks actual size and content with the supplied verifier. The transport owns cleanup of that file. The session exposes bytes by manifest index only after all checks pass. It neither installs files nor executes scripts.
4. The host drives `GameplaySession::tick` on the session thread. Authentication has a 10-second deadline. Resource loading allows 30 seconds between progress events. Call `spawned(local)` after resource readiness and server spawn approval. Submit complete decoded rosters to `update_players` using engine coordinates, radians and normalized IDs. Aura handles interior and dimension filtering, interpolation and removal of absent players.
5. Close, timeout and explicit disconnect detach outstanding callbacks and release session resources. Call `disconnect_mta()` before selecting a new backend. Any pointer obtained from `mta_session()` expires at teardown.

The `mta_session` CTest case exercises this path without sockets. CRC32 is a fixture choice only. The Flutter launcher keeps MTA browsing available and rejects attempts to route MTA gameplay through the SA-MP channel.

## Shared architecture

- `GameplaySession` owns the authoritative gameplay lifecycle, resource transport, diagnostics, SA-MP session and cleanup.
- `GameplayWorld` owns streaming, collision, camera, entities, attachments, vehicles, checkpoints, pickups, HUD state and renderer-facing `PreviewScene` submissions.
- `WorldWindow`/`GameplayFiles` resolve IDE, IMG, DFF, TXD and COL assets with bounded streaming and cache budgets.
- RenderWare readers (`renderware.hpp`), shared scene batches and the iOS Metal/Android GLES hosts are backend-neutral consumers.
- `GroundCollision`, `VehiclePool`, `GameplayController`, animation/skinning and traffic components are reusable physics/gameplay interfaces.
- `ResourceTransport` is the asynchronous HTTP boundary. It validates size/CRC before atomic installation and rejects stale session callbacks.
- `AudioMixer` exposes PCM mixing independent of Android AudioTrack or iOS AVAudioEngine output.

## Existing launcher/query functionality

The Flutter launcher already models `Engine.mta`, queries MTA servers through `lib/query.dart`, displays player counts/rules, stores server selections and explicitly refuses to start MTA gameplay. `lib/main.dart` currently offers browsing/live query only; it must be changed only when a real backend exists.

## Recommended separate backend

`MtaClientSession` now exists beside `SampClientSession` with an injected `MtaTransport`. It validates endpoint/nickname bounds and provides explicit connecting, authenticating, resource-loading, spawned, failed and disconnect states. Challenge bytes are passed to a caller-supplied authenticator and never interpreted as guessed MTA wire data. The backend should next expose:

1. UDP/TCP connection lifecycle, challenge/authentication and anti-cheat-required handshake.
2. Reliable packet channels, sequence/ack handling and server disconnect reasons.
3. Wire manifest decoding, approved download origin policy and persistent resource installation.
4. Wire-level synchronization, outgoing local movement and non-player entities.
5. Chat, HUD, camera, interiors, vehicles and streamed objects.
6. A sandboxed Lua runtime boundary for server-approved client scripts, with explicit capability limits and host lifecycle teardown.

The backend must never bypass authentication, anti-cheat or resource verification. Keep protocol parsing separate from gameplay presentation and add malformed-packet fixtures for every message.

The native integration enforces 4 KiB challenge and response bounds. A compatible adapter must still supply actual authentication, handshake and event decoding before enabling mobile gameplay launch.

## Wire-compatibility escalation

The pinned sparse tree exposes only the `CNet`/`NetBitStreamInterface` contracts (`Client/sdk/net/CNet.h`, `Shared/sdk/net/bitstream.h`, `Shared/sdk/net/Packets.h`, `Shared/sdk/net/rpc_enums.h`) and client serializers in `Client/mods/deathmatch/logic/CNetAPI.cpp`. It does not contain the concrete CNet implementation, RakNet library/build target, server handshake/auth counterpart, or platform socket/crypto glue. The upstream root is GPL-3.0. Attempted selective retrieval and generic RakNet substitution cannot provide verified MTA mobile compatibility. Viable escalation is explicit approval for a separate GPL backend with complete corresponding source, or an independently licensed MTA protocol/transport implementation plus authorized fixtures.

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
- MTA live gameplay remains unavailable. Flutter supports MTA queries and browsing.
