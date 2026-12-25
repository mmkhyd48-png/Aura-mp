# Aura MP

Aura MP 1.0.0 is a Flutter launcher and experimental native GTA SA asset runtime for Android and iOS. It queries SA-MP/open.mp and MTA:SA servers, opens native SA-MP gameplay with compatible imported game assets, supports an opt-in MTA companion through the [Aura server resource](mta/README.md), and manages private game files and mods in app storage. It is not a finished replacement for GTA: San Andreas or an ordinary MTA multiplayer client.

## Build

Use Flutter 3.50.3, a full Java 21 JDK (including javac), and the Android SDK for the local Android build. Java source/target compatibility remains 17. The Android build uses SDK platforms 35 and 36, NDK 28.2.13676358, and CMake 3.22.1.

```sh
flutter pub get
flutter analyze
flutter build apk --debug --target-platform android-arm64,android-x64 --split-per-abi
# Optional optimized test build:
flutter build apk --release --target-platform android-arm64,android-x64 --split-per-abi
```

Split APKs are written under `build/app/outputs/flutter-apk/` (for example, `app-arm64-v8a-debug.apk`). Local build and test do not require GitHub Actions. An iOS build requires a compatible Xcode/macOS environment and signing. The Android release-mode build uses the debug key by default. To sign it with your distribution key, set `AURA_KEYSTORE_PATH`, `AURA_KEYSTORE_PASSWORD`, `AURA_KEY_ALIAS`, and `AURA_KEY_PASSWORD` in the build environment. The unsigned IPA requires signing before iOS can install it.

## Launch and storage

The SA-MP/open.mp Play Online action opens the native GLES/Metal runtime with the imported game directory and selected endpoint. Play offline opens the imported native world, with Android installed-GTA fallback when no suitable imported world is available. Selected controlled local open.mp server flows have passed native and actual Android-emulator join/spawn, mapped on-foot and vehicle touch controls, and one-session five-stop movement in all three cities and countryside using a private full-map import; ordinary public server compatibility, full GTA mission/AI simulation, complete interiors, anti-cheat-protected server admission and physical-device performance are not established. MTA:SA live queries and an authorized companion resource are supported, not stock MTA client admission. The official anti-cheat-preserving launcher requirement is not bypassed.

The app stores imported files in the `Aura MP/Game` folder inside its documents directory. On iOS that directory is available from Files. Use one or more authorized ZIPs (select the parts together), or choose the game folder. The importer validates and merges archives sequentially, stopping if a part fails. A flat converted native map can be detected without original folder names; actual native validation and loading still determine whether gameplay is possible. The Files Ready badge checks expected original folders. Disabled mods live in `Aura MP/Disabled Mods`. Import and install packages sourced from files you trust and have permission to use.

## Android gameplay controls and world detail

Gameplay opens in landscape, with a movement joystick, camera swipes, run,
jump, crouch, contextual vehicle entry and the SA-MP action, fire and aim
key states. Driving switches to accelerator, brake, handbrake and horn. The
Controls menu offers analog steering, digital left/right arrows or a steering
wheel, joystick dead zone and camera sensitivity. These are independently
implemented mobile controls, not the original game's full widget engine.
The current multiplayer fire/aim buttons send mapped network inputs; a
complete native weapon and damage system is not implemented.

If you have an authorized original mobile shared texture archive, recover
compatible HUD/icon textures into your private import with:

```sh
python3 tool/import_mobile_controls.py \
  --texture-bin /path/to/textures/txd.bin \
  --output /path/to/private-game-folder
```

The output is an optional `controls/` directory with the original fist,
lock-on, arrows and radar symbols when present. Missing art uses Aura-created
vector fallbacks built for Aura; do not redistribute the imported textures.
The Graphics menu selects Low, Balanced or High world detail with bounded
streaming memory. High loads more scenery and requires more device
resources; it does not recover missing world/interior assets or guarantee a
particular frame rate. The runtime uses original seat/wheel dummies when
available and reuses the supplied original wheel mesh for missing wheel
instances, rather than drawing a coarse low-detail chassis over the full car.
Seated animations are optional; absent compatible clips do not draw a
standing pedestrian through a visible car.

## Package manifests

Set a manifest URL in Settings and tap Refresh. The bundled manifest offers an offline field guide. Use `platforms` to target Android, iOS, or both. Use `target: "modloader"` to install relative to the modloader directory. Game packages default to the game directory. Use HTTPS and add a `sha256` field with the ZIP's lowercase hexadecimal SHA-256 digest to verify downloads.

```json
{
  "packages": [
    {
      "id": "practice-maps",
      "name": "Practice maps",
      "version": "1.2.0",
      "description": "Community practice maps",
      "sizeMB": 14.8,
      "platforms": ["android", "ios"],
      "target": "modloader",
      "url": "https://example.org/releases/practice-maps.zip"
    }
  ]
}
```


### Offline mobile world sample import

For a private, legally obtained mobile cache and original GTA SA data directory, the experimental tool imports a **partial outdoor world sample** (Los Santos by default, or all districts with `--region all`):

```bash
python3 tool/import_mobile_world_sample.py \
  --models-img /path/to/models/game.img \
  --textures-bin /path/to/textures/game.bin \
  --data-dir /path/to/original/data \
  --dragonff-dir /path/to/separate/DragonFF-checkout \
  --region all \
  --output /path/to/new-empty-folder
```

DragonFF is a separate GPLv3 dependency used only for offline conversion; it is not included or linked into Aura. The tool accepts validated raw or run-length encoded BC1/BC3 blocks, explicit texture affiliates, and compatible static model samples, checks binary placement IDs against collision headers, and reports omissions. Do not distribute generated IMG, COL, IPL, IDE or texture content unless you have permission. This is a test import, not a complete world or release asset package. The optional `--include-backup-only` includes original-backup streaming model IDs with no independent collision ID, such as foliage and LOD objects; their placements are counted separately in the import report and remain provisional. Explicitly ambiguous collision IDs are never accepted by this fallback. Use repeatable `--shared-textures-bin` arguments to resolve material names absent from the primary texture archive. Use `--include-environment` to retain the original private weather, water, vehicle handling and colour configuration alongside the converted assets. The optional `--include-interiors` includes original nonzero-area placements from the supplied archive; `--interiors-only` isolates those variants for local testing. Missing interior assets remain missing, and nonzero area IDs do not imply complete rooms.

The optional local acceptance harness can test the resulting private world at
road/ground samples in the original data's Los Santos, San Fierro, Las Venturas
and countryside regions. Build it with `-DAURA_WORLD_ASSET_TEST=ON`, then run
`world_asset_live_test /path/to/private-import /path/to/original/data/map.zon`.
It is intentionally not part of CTest or CI. The Android NDK build also supports the optional `-DAURA_ANDROID_ACCEPTANCE_TEST=ON` target, `android_native_movement`, for separately verifying the Android native engine against a local host/emulator-bridge server without claiming touchscreen or GPU acceptance. The same build provides `export_visual_bounds <private-import> <private-import>/visual_bounds.dat`, which measures actual converted model geometry for visibility selection. The optional root-level file remains private and falls back to collision spheres when model measurements are absent. The opt-in `samp_multiregion_touch_live` host acceptance fixture walks one connected session through Los Santos, San Fierro, Las Venturas, countryside and back to Los Santos. The optional Android native acceptance targets also cover two-client replication, original vehicle movement and area teleports; native shell tests are distinct from actual APK touch testing.


For server-assigned stock pedestrian skins, the optional private importer
`tool/import_mobile_stock_peds.py` reads the original `peds.ide` and user-owned
mobile geometry/texture banks. Put its numeric DFF/TXD outputs under
`character/stock/` alongside the already prepared `character/locomotion.ifp`
and its mapping. The runtime loads at most 24 requested stock variants per
session and falls back to the default character where an asset is unavailable
or malformed. The optional local `samp_stock_skins_live` target checks two real
loopback clients against the supplied stock-skin Pawn fixture. Assets are
private; do not include them in the repository or an APK. The optional `stock_ped_asset_live_test` validates each supplied numeric stock skin in the shared original idle/walk/sprint clips; its denominator is the locally converted models, not the whole GTA roster. The `tool/extract_mobile_extra_animations.py` tool extracts optional original relaxed-sitting and surface-swimming alternatives into `character/`; they are not exact stock steering/entry animations.

For a private test of one original vehicle or static pedestrian, use
`tool/import_mobile_actor.py` with the same model and texture archives,
the separate DragonFF checkout, `--shared-textures-bin` for a local shared
texture archive, `--model` and a new `--output` directory. It requires the
complete original atomic table and all referenced material textures.
`--static-bind-pose` is an explicit non-animated pedestrian test option. It uses the original skin binding and named skeleton joints to bake an upright, grounded static mesh; this static option does not implement character animation. Alternatively, use
`--preserve-skin` to export original skin weights and hierarchy, then
`tool/extract_mobile_animation.py` with the private IMG, an existing ANP3
bank and explicit idle, walk, sprint clip names to write the original animation
bank plus a `.locomotion` sidecar. The runtime grounds the original idle pose
and anchors horizontal root movement to the gameplay controller. The actual
tested bank is an alternate muscle locomotion set, not the missing base ped
bank. For the discovered game-directory multiplayer entry, place the private
converted files under `character/male01.dff`, `character/male01.txd`,
`character/locomotion.ifp`, and `character/locomotion.ifp.locomotion`.
Absent or invalid optional animated packs fall back to the static IMG
character. Do not distribute original conversions. For original standard vehicles,
`tool/import_mobile_vehicles.py` uses the private mobile IMG, primary/shared
texture banks and original user-provided vehicles.ide to build a separate
`vehicles.img` and compatible `vehicles.ide`. Its repair path validates
complete original geometry/atomic tables and corrects stale compressed
container lengths without guessing missing bindings. Place both files beside
the private converted world for standard vehicle streaming.


### Optional original navigation data

When authorized original mobile IMG and data backup files are available, recover
navigation and population files for the private game directory:

```sh
python3 tool/import_mobile_paths.py \
  --models-img /path/to/models/game.img \
  --data-zip /path/to/original/data-backup.zip \
  --output /path/to/empty/private-path-folder
```

Import the resulting files at the same game root. When present, the native
runtime discovers all 64 path regions and bounded population configuration.
Offline traffic follows validated original links; multiplayer does not create
local actors on behalf of the server. Android radar uses the original road
links and current actor markers. No game files are included in the launcher.
