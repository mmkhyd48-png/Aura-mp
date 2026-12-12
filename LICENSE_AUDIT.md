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
