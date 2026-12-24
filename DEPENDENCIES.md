# Dependencies and supplied references

## Legacy RakNet compressed-text decoder

The default English frequency table is reproduced from BSD-licensed
[Oculus/Facebook RakNet StringCompressor.cpp](https://github.com/facebookarchive/RakNet/blob/1a169895a900c9fc4841c556e16514182b75faf8/Source/StringCompressor.cpp).
See [origin record and license](native/third_party/raknet_string/ORIGIN.md).
Its values exactly match the release-pinned legacy RakNet source, which
was locally compiled only to produce independent wire fixtures. No legacy
network implementation or binary is included. Aura's decoder implements
the independently bounded tree and legacy 16-bit length.

## Authentication fixture dependency (2026-12-24)

The custom loopback test proof uses HMAC-SHA-256 from the pinned Unlicense
[hmac_sha256 source](https://github.com/h5p9sl/hmac_sha256/tree/9445307885b86fb997b10f49ada5bee47496950a).
See [origin notes](native/third_party/hmac_sha256/ORIGIN.md). The upstream SHA-256
implementation credits Tom St Denis and WaterJuice. The imported implementation
is adapted only to stream two segments without an unchecked allocation.
This is not an MTA Blue network dependency or anti-cheat implementation.

This milestone adds no third-party game dependency. Native builds use a C++17 compiler and CMake 3.16+. License screening is recorded in [LICENSE_AUDIT.md](LICENSE_AUDIT.md).

- **Mobile SA 0.2.1**. The supplied inventory lists 602 entries and 20 ARM64 libraries, including `libGTASA.so`, `libMobileSA.so`, `libMobileSA_Net.so`, `libMobileSA_LauncherData.so`, `libOpenAL64.so`, `libBASS.so`, `libflutter.so`, and `libapp.so`. Dependency metadata records `libMobileSA.so` depending on `libGTASA.so`. Protocol behavior was not established.
- **ReSA 1.2.3**. The inventory records ten thin 64-bit Mach-O files, iPhoneOS minimum 15.1, and frameworks including `alyn_resa`, `alloader`, Flutter and bass. The boot/client logs show an A16 Metal device opening, shader compilation, RenderWare initialization, model preregistration and NetGame initialization. Lua filenames describe candidate modules rather than proof of execution. The texture log records lookup misses. The Flutter log shows an ARM64 launcher process and launcher-side errors.
- **Valrise**. The supplied inventory records 78,428,832 bytes, 1,241 entries, and both ARM32 and ARM64 libraries. It lists `libGTASA.so` and no standalone `ValriseCustomVehicles.asi` or Lua file. The inventory cannot establish the vehicle protocol, synchronization behavior, or extension ownership.

## Engine reuse decision

- [openSA](https://github.com/LakoMoor/openSA/tree/4ec5242c8cbdb628566ea6459d2658b4b40c0d3f) lists MIT and separates `sa_port` from a Windows/D3D9 viewer that links `winmm`. Its `sa_data` target includes IDE/IPL, streaming and COL bounds, with separate animation and vehicle-physics sources. Unmodified Linux compilation hit Windows-only `_fseeki64`/`_ftelli64`. A scratch build mapping those calls to POSIX equivalents compiled `sa_data` on Linux and Android ARM64/API 24. Prefer this slice to a new world loader. Full mobile portability, runtime behavior and file-level provenance of executable-derived or third-party portions remain to be checked before copying code.
- [librw](https://github.com/aap/librw/tree/18532c2e13efbc1aa43f0b00b4459831f9414de0) lists MIT. The headless NULL backend compiled on Linux. Its DFF/TXD readers are candidates for expanding asset support. It has OpenGL and D3D9 backends but no Metal backend in the screened build. Keep Aura’s Metal path and evaluate codecs independently.
- The existing [license audit](LICENSE_AUDIT.md) still applies to both gta-reversed repositories. The desktop project targets an original executable, and standalone completeness and redistribution assumptions for the Android project remain open. Prefer openSA’s separable world-data layer over adopting either as the full mobile runtime.

The probes used scratch checkouts. The subsequent world-foundation milestone imported only the pinned TextData and BinaryIpl sources, with notices and input hardening. The portability probes did not import librw, the desktop viewer, game binaries or assets. See [import record](native/third_party/opensa/ORIGIN.md).

The pinned openSA IFP and COL slices are now included with their MIT notice. VehiclePhysics remains a candidate only. openSA credits reVC and GTA Reversed for portions of its vehicle model, so Aura needs a file-level provenance decision before importing it. No vehicle simulation code was copied.
