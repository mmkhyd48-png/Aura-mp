# License and source screening

Public repository metadata, top-level trees and selected READMEs were checked on 2026-12-12. This is intake screening. A candidate revision, dependency notices and distribution terms still need review before reuse. No candidate code or binary was integrated.

| Candidate | Evidence and decision |
| --- | --- |
| [gta-reversed-android](https://github.com/gta-android/gta-reversed-android) | MIT indicated. Android project for GTA:SA 2.10 and README expects the original APK for development. Standalone engine completeness and redistribution assumptions need verification. |
| [gta-reversed](https://github.com/gta-reversed/gta-reversed) | No license identified in the top-level check. Windows x86 DLL targets an original game executable. Unsuitable as a portable runtime. |
| [SanAndreasUnity](https://github.com/in0finite/SanAndreasUnity) | MIT indicated. Unity C# project with Unity assets and package manifests. Format reference candidate, not a reusable C++ engine. |
| [SAMP-Mobile](https://github.com/kuzia15/SAMP-Mobile) | Main is documentation. The GTA-2.11 branch has an Android Gradle app tree. No top-level license identified there. Verify source provenance and permission before reuse. |
| [open.mp](https://github.com/openmultiplayer/open.mp) | MPL-2.0 indicated. Server, SDK and shared trees. Supports authorized development server use. Evaluate transport code per file before reuse. |
| [MTA Blue](https://github.com/multitheftauto/mtasa-blue) | GPL-3.0 indicated. Client, server, shared and vendor trees. Mobile build and desktop dependencies require a dedicated port audit. |
| [MTA Resources](https://github.com/multitheftauto/mtasa-resources) | MIT indicated. Lua resources. Review per-resource assets and notices before adopting. |
| [Valrise MonetLoader OSS](https://github.com/RedlineDevs/Valrise-MonetLoaderOSS) | GPL-3.0 indicated. C++/CMake Android Lua loader designed for Valrise. Not evidence of a licensed vehicle protocol or iOS engine. |
| [samp-custom-vehicles](https://github.com/YeyoDiego223/samp-custom-vehicles) | No repository-root license identified. README describes Win32 server and ASI client tooling. Keep as reference pending permission and technical review. |

Compiled third-party frameworks and Rockstar game assets require separate authorization. Keep game data user-provided or obtain explicit distribution rights.

## Complete-runtime decision

The focused runtime review on 2026-12-13 does not identify a complete reusable Android+iOS engine that can be integrated into Aura MP.

- `openSA` is the strongest reusable world-data and gameplay-source candidate under MIT, but its separable `sa_data` pieces are not a complete renderer, Android runtime, iOS runtime or mobile input layer. Its viewer and executable-derived portions need separate provenance review.
- `librw` is MIT and provides RenderWare-compatible codecs and rendering backends. It is a library, not a GTA game runtime, and the screened tree has no Metal backend suitable for direct iOS integration.
- `gta-reversed-android` is the closest Android runtime candidate and is indicated MIT. It targets a particular original Android GTA:SA build, expects original game files, and has Android-specific hooks and packaging. It does not provide a portable iOS/iPadOS runtime. Integrating it would create an Android-only fork rather than the requested shared engine.
- `gta-reversed` is a desktop Windows/x86 executable-matching project. `sa_modern` is also desktop-oriented. Neither supplies a mobile ARM64 runtime or iOS Metal integration.
- `gtasa-android-matching` is an Android executable-matching foundation, not a self-contained cross-platform game runtime. It still depends on original game binaries and requires a file-level license and provenance audit before reuse.

The exact blocker is the absence of a source-available, legally reusable, complete ARM64 Android plus ARM64 iOS game runtime with compatible asset, rendering, input and platform layers. Aura should keep the verified shared gameplay and multiplayer adapters while treating `openSA` and `librw` as selectively reusable components. A complete runtime integration requires either explicit authorization for a platform-specific engine or a new upstream project that supplies both mobile targets.

The first accepted component import is openSA's MIT `Handling` and `VehiclePhysics` pair at revision `4ec5242c8cbdb628566ea6459d2658b4b40c0d3f`, with attribution retained in `native/third_party/opensa/ORIGIN.md`. It is compiled as an isolated target and covered by a focused regression test before any gameplay adapter replaces Aura code.
