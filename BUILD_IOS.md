# iOS and iPadOS builds

GitHub Actions on macOS has compiled the Flutter launcher and uploaded an unsigned IPA. See [README.md](README.md) for packaging. The C++ resource library and Objective-C++ MetalKit preview are standalone CMake targets. Native CI is configured to cross-compile them for iOS ARM64. The hosted iOS ARM64 native compile passed. Runner now links Metal and MetalKit and contains the preview bridge.

An installable device build requires an authorized Apple account, signing identity, and a matching provisioning profile. Standard Xcode signing and IPA export apply. Native engine compilation and physical-device checks remain pending.

## Device preview

Install the preview IPA after signing it with a provisioning profile for the device. Open **Files & Mods → Game → Preview DFF + TXD** and follow the same fixture and game-asset checks as [Android](BUILD_ANDROID.md#device-preview). Test on both an iPhone and an iPad. Record the device model, OS version, and whether each pair rendered after rotation.

The map-preview IPA uses the same [fixture and picker sequence](BUILD_ANDROID.md#map-section-fixture) after signing and provisioning.

## Current build candidate (manual, unsigned)

This repository now provides a single no-sign build script:

```sh
bash tool/build_ios_unsigned.sh
```

Run on macOS with Xcode's iPhoneOS SDK, Flutter stable, and Xcode command-line
tools installed. It validates Runner source membership, resolves Flutter
dependencies, builds the device application with `flutter build ios --release
--no-codesign`, verifies the executable contains arm64 only, and packages the
actual `Runner.app` into `build/export/Runner.ipa` with a SHA-256 checksum. This
is **unsigned** and is not immediately installable. No account, certificate,
billing, artifact upload or GitHub Actions invocation is performed by the
script. Running it on Linux fails immediately rather than creating a fake IPA.

To run on a Mac without signing first, use an Apple-Silicon iPhone/iPad
simulator with Metal support:

```sh
flutter pub get
flutter build ios --simulator --debug
xcrun simctl list devices booted
xcrun simctl install booted build/ios/iphonesimulator/Runner.app
xcrun simctl launch booted com.auramp.launcher
```

The iOS Flutter entrypoints now check Metal availability at runtime rather than
unconditionally rejecting simulator builds. Simulator support is a test path,
not a verified simulator run and not proof of performance on an iPad.

### No-cost options, without GitHub Actions

- An already authorized Mac can run the script above. Xcode's free Apple Account
  Personal Team can provision the user's own connected device; Apple says the
  devices and provisioning expire after seven days and must be refreshed.
  See [Apple Developer account overview](https://developer.apple.com/help/account/basics/about-your-developer-account/).
- An existing Codemagic **personal** account can run the root `codemagic.yaml`
  workflow, `aura-ios-unsigned`, on a Mac mini M2. As of December 29,
  2026, the free personal-tier monthly allowance is 250 Mac mini M2 minutes
  (additional Linux minutes are not a substitute for Apple SDK compilation).
  See [Codemagic pricing](https://codemagic.io/pricing/) and
  [the free-plan change](https://blog.codemagic.io/m2-queue-and-free-plan-changes/).
  This workflow is manually launched, capped at 45 minutes per build and has no
  publishing step or webhook triggers. Keep billing off and check available
  included minutes before starting. To use a private repo, connect the GitHub
  integration to **only** the Aura MP repository, add it as a Flutter app,
  use the chosen development branch, then start this workflow manually.
  See [Codemagic repository setup](https://docs.codemagic.io/getting-started/github/).
  No new account or third-party access is created automatically.

### Acceptance testing after an actual build

1. Verify launcher launches through Flutter and no missing native symbol error.
2. Import lawful local world fixtures via Files & Mods; validate missing then
   corrected folder. Open native DFF preview and offline world gameplay.
3. Rotate iPhone/iPad, set Low/Medium/High/Custom; confirm drawable resolution
   follows logical screen bounds, not repeatedly shrinking. Verify water is
   projected with the world (not screen-space bands) and fog tracks scene state.
4. Connect to an authorized local SA-MP/open.mp server: verify spawn, standard
   message/input/password dialogs, chat, map HUD and controls. Check list-style
   dialogs separately; full list-style UI remains outstanding.
5. Exercise background/foreground, close gameplay, repeat entry, and verify
   audio rate, no stuck touch input, no continuing network resources, and no
   crashes when downloads complete after disconnect.
6. An operator-installed MTA companion session is not native MTA admission.
   Verify companion UI separately from ordinary MTA join and record limitations.
7. Repeat on a signed physical ARM64 iPhone/iPad; record device/OS, GPU frame
   time, controls and actual multiplayer logs. Simulator results do not replace
   device checks.

Linux source-only evidence: `python3 tool/ios_source_audit.py` checks Runner
source membership, framework settings, document sharing, network permission
and Flutter bridge method presence. It is not an Apple SDK compilation.
