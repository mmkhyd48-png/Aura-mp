# iOS and iPadOS builds

GitHub Actions on macOS has compiled the Flutter launcher and uploaded an unsigned IPA. See [README.md](README.md) for packaging. The C++ resource library is not yet linked into Runner.

An installable device build requires an authorized Apple account, signing identity, and a matching provisioning profile. Standard Xcode signing and IPA export apply. Native engine compilation and physical-device checks remain pending.
