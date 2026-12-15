# Aura MP iOS release checklist

## Source readiness

- [x] `ModelPreview.mm` validates game directories and constructs `GameplaySession` off the main thread.
- [x] Flutter channel `com.auramp.launcher/client` routes folder selection, directory validation, offline gameplay and multiplayer launch.
- [x] `resource_transport.mm` is a Runner source-phase member; session teardown cancels downloads before transport destruction.
- [x] Runner links Metal, MetalKit and AVFoundation in Debug and Release configurations; UIKit is linked for the Metal target.
- [x] Native C++ sources use bounded asset reads and generation-safe resource callbacks.

## macOS/Xcode build

```sh
flutter pub get
flutter build ios --release --no-codesign
xcodebuild -workspace ios/Runner.xcworkspace -scheme Runner -configuration Release \
  -sdk iphoneos -archivePath build/AuraMP.xcarchive \
  archive CODE_SIGNING_ALLOWED=NO CODE_SIGNING_REQUIRED=NO
```

For an unsigned IPA, export the archive with an `ExportOptions.plist` using `method=development` and signing disabled, then verify:

```sh
file Payload/Runner.app/Runner
otool -arch arm64 -L Payload/Runner.app/Runner
shasum -a 256 AuraMP.ipa
```

## Device verification still required

- Build on macOS with Xcode and a real ARM64 iPhone/iPad.
- Import an authorized GTA SA resource directory through the folder picker.
- Verify first-launch extraction, directory validation and reconnect after background/foreground.
- Verify Metal world/object/water rendering, HUD, minimap, touch controls and audio interruption recovery.
- Verify SA-MP connect, spawn, chat, dialogs, checkpoints, pickups, camera/spectating and disconnect return to Flutter.
- Verify NSURLSession downloads while leaving gameplay and after reconnect.
- Run an Xcode AddressSanitizer/UndefinedBehaviorSanitizer scheme on device.

This Linux workspace cannot compile or sign an IPA; no IPA artifact is claimed.
- Stress validation: the deterministic multiplayer fixture passes under ASan/UBSan leak detection. Non-sanitized RSS and sanitizer RSS are not directly comparable because sanitizer shadow memory inflates process usage.
- Build readiness audit: verify Xcode target membership for `resource_transport.mm`, `mesh_preview_metal.mm` and Runner Swift sources; link MetalKit, AVFoundation and Network; use ARM64 `iphoneos` SDK on macOS Apple Silicon. Keep the unsigned workflow in `.github/workflows-draft` and activate manually only when Actions quota is available.
- First-launch recovery: the Flutter launcher invokes native `validate_game_assets` before gameplay, reports missing/empty/truncated IDE/IPL/IMG/COL files, and exposes Retry, Import Resources and Return to Launcher. Verify these actions on iPad, including a failed import followed by a successful retry. No GameplaySession or Metal resources should be allocated on a failed preflight.
- Lifecycle verification: background/foreground must pause Metal and AVAudioEngine, clear all touch-held controls, clamp the first resumed delta, recover a socket closed during suspension, and release streamed assets on memory warning. Closing the gameplay controller must disconnect SA-MP, cancel resource downloads and release audio/Metal resources. These paths are implemented at source level and require macOS/Xcode plus an iPad for runtime verification.
- First build-candidate smoke sequence: import an authorized resource folder; confirm invalid/truncated assets show Retry, Import Resources and Return to Launcher; retry after repair; open Graphics and verify Apply/Cancel/Reset; connect to an authorized server, spawn, background/foreground, verify controls/audio pause and reconnect; open Diagnostics and copy the log; close gameplay and confirm return to Flutter without leaked audio/network state. Run the inactive draft workflow manually only after Actions quota is available.
