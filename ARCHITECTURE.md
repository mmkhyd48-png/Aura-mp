# Architecture

Flutter owns branding, menus, configuration and launcher workflows. The existing Kotlin and Swift method channels handle mobile file selection and external client handoff.

`native/aura_resources` is a C++17 static library built from `native/CMakeLists.txt`. The IMG reader takes a seekable input stream and returns case-insensitive names with byte offsets and sector-aligned sizes. It indexes only the directory, bounds entries against the file, and never extracts to a path. DFF/TXD decoding and payload streaming are future consumers. [IMG v2 format](https://gtamods.com/wiki/IMG_archive)

Planned interfaces place JNI and Swift/Objective-C++ at the platform boundary. Renderers and audio stay platform-specific. SA-MP and MTA will have independent session and protocol implementations above a shared resource layer.
