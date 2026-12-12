# Aura MP project status

## Current phase

Phases 1–3 are recorded in the prior audit. Phase 4 now has portable resource indexing, mesh and texture decoding, and standalone platform preview targets.

## Completed and verified

- Preserved the IMG v2 directory reader and Flutter launcher. Added a bounded RenderWare cursor and shared C++ mesh and RGBA8 texture types.
- DFF imports unskinned, non-native indexed geometry with one position morph target, optional normals, vertex colors and a first UV set. Frame transforms, materials, skinning and native geometry remain pending.
- TXD imports D3D9 A8R8G8B8, X8R8G8B8, DXT1 and DXT5 textures. Later mip levels are validated but only the base image is returned. Mobile-native, paletted and other codecs are pending.
- Added a flat mesh inspection projection, a MetalKit view factory and an OpenGL ES 3 draw entry point. Both consume the shared types and an explicitly selected texture. Android now has a standalone JNI-backed GLSurfaceView host for the first mesh and texture. Launcher and device-only preview entry points remain pending.
- Host Release CTest passed both suites. RenderWare and preview fixtures passed warnings-as-errors with ASan and UBSan. Android NDK compiled and linked the ARM64 GLES preview and JNI bridge. The view compiled against API 36 with javac warnings treated as errors. Metal is implemented in source and its compilation is pending on macOS. Neither preview was rendered on a mobile device.

## Build baseline

The prior Android debug APK was built locally. The prior GitHub run produced an unsigned iOS 1.0.0+1 IPA and its contents were verified. The Android release job stopped at a missing `sdkmanager`. The workflow now sets up Android command-line tools before calling `sdkmanager`, and native CI has an iOS ARM64 compile step. These hosted changes have not run. See [test results](TEST_RESULTS.md) for the evidence and pending checks.

## Changed files

`native/`, the native and mobile workflow files, and the development documents. Flutter launcher code and platform bridges are untouched in this checkout.

## Blockers and next task

No buildable, authorized iOS engine was established by the audit. SA-MP and MTA gameplay, documented Valrise integration, and physical-device acceptance remain pending. See [Blockers](BLOCKERS.md).

**Next**: mount the MetalKit and GLSurfaceView hosts in device-only preview entry points. Feed both a legally obtained DFF/TXD pair, record real device screenshots and rendering results, then add DFF frame transforms and material-to-texture binding for scene placement.
