# Blockers

- **Engine reuse**. The focused review found no complete source-available Android ARM64 plus iOS/iPadOS ARM64 runtime. `gta-reversed-android` is Android-specific and depends on original game binaries. `gta-reversed` and `sa_modern` are desktop-oriented. `openSA` and `librw` are selectively reusable libraries/components, not full runtimes.
- **Multiplayer**. A mobile gameplay backend still needs protocol implementation or licensed integration and authorized test servers. Server queries alone do not verify gameplay.
- **Valrise**. Before server-specific implementation, obtain developer-provided protocol and asset registration documentation plus permission to test. No additional binary is required for the current milestone.
- **Release**. Android hosted release stopped because `sdkmanager` was missing from PATH. iOS distribution requires authorized signing and provisioning. Physical Android, iPhone and iPad devices are needed for acceptance.
- iOS compilation remains blocked by the Linux host lacking Xcode/iPhoneOS SDK. The inactive unsigned IPA workflow is prepared for a macOS runner but has not been executed.
- Remaining release blocker: genuine Xcode/ARM64 compilation, signing and iPad runtime verification require a macOS Apple-Silicon host. No source-level Objective-C++/Metal blocker was confirmed in this audit.
- SA-MP 3D text labels remain blocked at the protocol boundary: pinned open.mp `Shared/NetCode/textlabel.hpp` exposes server write fields but does not provide a client compressed-string read implementation. No layout or decoder is being guessed.
