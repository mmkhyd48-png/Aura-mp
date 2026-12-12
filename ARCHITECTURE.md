# Architecture

Flutter owns branding, menus, configuration and launcher workflows. The existing Kotlin and Swift method channels handle mobile file selection and external client handoff.

`native/aura_resources` is a C++17 static library built from `native/CMakeLists.txt`. The IMG reader takes a seekable input stream and returns case-insensitive names with byte offsets and sector-aligned sizes. It indexes only the directory, bounds entries against the file, and never extracts to a path. DFF geometry and D3D9 TXD decoding now consume standalone bounded byte views. IMG payload streaming into those readers is still pending. [IMG v2 format](https://gtamods.com/wiki/IMG_archive)

Planned interfaces place JNI and Swift/Objective-C++ at the platform boundary. Renderers and audio stay platform-specific. SA-MP and MTA will have independent session and protocol implementations above a shared resource layer.

The preview layer packs aspect-fitted positions and UVs for an explicitly selected texture. The MetalKit factory owns its drawable pipeline. The Android GLSurfaceView host owns its GLES 3 surface and calls the native renderer via JNI on demand. Its first-mesh/first-texture selection can be replaced by material binding once scene loading is implemented. Both are standalone targets, separate from the Flutter launcher.
