# iOS and iPadOS builds

GitHub Actions on macOS has compiled the Flutter launcher and uploaded an unsigned IPA. See [README.md](README.md) for packaging. The C++ resource library and Objective-C++ MetalKit preview are standalone CMake targets. Native CI is configured to cross-compile them for iOS ARM64. That job has not yet run. Runner integration is pending.

An installable device build requires an authorized Apple account, signing identity, and a matching provisioning profile. Standard Xcode signing and IPA export apply. Native engine compilation and physical-device checks remain pending.
