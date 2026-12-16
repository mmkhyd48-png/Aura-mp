# Aura MP — MTA transition handoff

Status: planning only. The MTA backend is not implemented or connected to gameplay in this branch.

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

Create `MtaClientSession` beside `SampClientSession`; do not alter SA-MP transport ownership. The backend should expose:

1. UDP/TCP connection lifecycle, challenge/authentication and anti-cheat-required handshake.
2. Reliable packet channels, sequence/ack handling and server disconnect reasons.
3. Resource manifest/download/verification using `ResourceTransport` and the existing atomic cache.
4. Server-authoritative player/entity synchronization mapped into `GameplayWorld` adapters.
5. Chat, HUD, camera, interiors, vehicles and streamed objects.
6. A sandboxed Lua runtime boundary for server-approved client scripts, with explicit capability limits and host lifecycle teardown.

The backend must never bypass authentication, anti-cheat or resource verification. Keep protocol parsing separate from gameplay presentation and add malformed-packet fixtures for every message.

## Official references and licensing

Primary reference: https://github.com/multitheftauto/mtasa-blue . Use a pinned revision and selective source retrieval. MTA blue is GPL-3.0-or-later; do not copy GPL implementation into Aura or change Aura's license without explicit approval. Prefer independently implemented protocol code from public specifications or separately licensed components. Record SPDX/license notices for every reused file.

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
- MTA gameplay is not yet implemented; the Flutter MTA path remains query/browser-only.
