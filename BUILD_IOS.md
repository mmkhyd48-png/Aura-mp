# iOS and iPadOS builds

GitHub Actions on macOS has compiled the Flutter launcher and uploaded an unsigned IPA. See [README.md](README.md) for packaging. The C++ resource library and Objective-C++ MetalKit preview are standalone CMake targets. Native CI is configured to cross-compile them for iOS ARM64. The hosted iOS ARM64 native compile passed. Runner now links Metal and MetalKit and contains the preview bridge.

An installable device build requires an authorized Apple account, signing identity, and a matching provisioning profile. Standard Xcode signing and IPA export apply. Native engine compilation and physical-device checks remain pending.

## Device preview

Install the preview IPA after signing it with a provisioning profile for the device. Open **Files & Mods → Game → Preview DFF + TXD** and follow the same fixture and game-asset checks as [Android](BUILD_ANDROID.md#device-preview). Test on both an iPhone and an iPad. Record the device model, OS version, and whether each pair rendered after rotation.

The map-preview IPA uses the same [fixture and picker sequence](BUILD_ANDROID.md#map-section-fixture) after signing and provisioning.
