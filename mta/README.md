# Connecting Aura MP to an MTA server

The `aura_link` server resource uses MTA's [Resource Web Access](https://wiki.multitheftauto.com/wiki/Resource_Web_Access) router. Aura signs in with a dedicated web account, maintains a live session, and displays server name, build, player count, map, mode, world time, weather and the number of connected Aura sessions. These connections have no player slot, gameplay authority or chat access. The regular ASE browser remains available without this resource.

## Server setup

1. Use an MTA 1.6 server with the HTTP router feature (r22639 or later). Install this folder as `mods/deathmatch/resources/aura_link/` with `meta.xml` and `server.lua` directly inside. Alternatively install `mods/deathmatch/resources/aura_link.zip` with those two files at the ZIP root. Install only one copy.
2. Create a dedicated, non-admin MTA account for each connection. Use a unique password and a name beginning with `aura_` followed by letters, digits or underscores. Never reuse a gameplay or administrator credential.
3. Merge the following group and rights into the existing `<acl>` in `mods/deathmatch/acl.xml`, substituting your dedicated account. Keep the default restrictions. The resource needs neither global HTTP access nor admin privileges.

```xml
<group name="AuraLink">
    <acl name="AuraLink" />
    <object name="user.aura_example" />
</group>
<acl name="AuraLink">
    <right name="resource.aura_link.http" access="true" />
    <right name="resource.aura_link.connect" access="true" />
</acl>
```

4. Register the resource inside the server configuration and load the updated configuration and ACL.

```xml
<resource src="aura_link" startup="1" protected="0" />
```

5. For remote use, terminate HTTPS on the **same hostname** used in the Aura server entry, with a trusted certificate. MTA uses HTTP Basic authentication. Keep the plain HTTP listener private. Forward only POST requests to `/aura_link/v1/open`, `/aura_link/v1/pulse` and `/aura_link/v1/close` to the MTA HTTP port, preserving the path, body and Authorization header. Disable caching and credential logging. Do not expose admin routes. Plain HTTP is accepted only for the literal loopback address `127.0.0.1`.
6. Select the MTA server in Aura using its **game port**. Tap **Connect**, enter the separate HTTPS port and dedicated account, then **Connect to resource**. Aura keeps credentials in memory for this session. Closing the sheet, disconnecting or backgrounding the app ends the connection.

## Session behavior

The server validates the configured game port and permits one active session per account, up to 64 connections. The app refreshes four seconds after each reply. Connection IDs and increasing sequence numbers distinguish sessions and reject stale requests. A missing heartbeat expires after 15 seconds, checked every second. Server-side Lua resources can listen on the resource root for `onAuraLinkConnect(name)` and `onAuraLinkDisconnect(name, reason)`. These events are local to the server.

HTTP 401 or 403 indicates an access problem. HTTP 409 indicates a game port mismatch, an existing connection for the same account, or an expired or stale session. HTTP 503 indicates that the resource is full.

## Reproduce the live integration test

Use a disposable [official Linux MTA server](https://linux.multitheftauto.com/) with its matching base configuration. Bind to `127.0.0.1`, use game port `22403` and HTTP port `22405`, set the server name to `Aura Loopback`, disable ASE and LAN broadcasts, and start only this resource. Use a fresh server with no players. Grant the two rights above to `aura_test1` and `aura_test2`. Give `aura_other` only the HTTP right to exercise denial. For this local test only, assign all three accounts the same disposable password and supply it through the process environment variable `AURA_TEST_PASSWORD`. Never commit it.

Run `flutter test --no-pub tool/mta_live_test.dart` from the repository root. The test opens two accounts, verifies isolation, stops heartbeats for 17 seconds, checks stale requests and reconnects. For the TLS variant, proxy `https://localhost:22443` to the same instance and set `AURA_TEST_TLS_CERT` to the test CA certificate path. Only the test process loads that trust anchor.

Both modes passed on the official Linux x64 v1.6-release-24159 server. The TLS test also passed with the zipped resource. Mobile runtime behavior and native player admission remain unverified.
