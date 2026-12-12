# Dependencies and supplied references

This milestone adds no third-party game dependency. Native builds use a C++17 compiler and CMake 3.16+. License screening is recorded in [LICENSE_AUDIT.md](LICENSE_AUDIT.md).

- **Mobile SA 0.2.1**. The supplied inventory lists 602 entries and 20 ARM64 libraries, including `libGTASA.so`, `libMobileSA.so`, `libMobileSA_Net.so`, `libMobileSA_LauncherData.so`, `libOpenAL64.so`, `libBASS.so`, `libflutter.so`, and `libapp.so`. Dependency metadata records `libMobileSA.so` depending on `libGTASA.so`. Protocol behavior was not established.
- **ReSA 1.2.3**. The inventory records ten thin 64-bit Mach-O files, iPhoneOS minimum 15.1, and frameworks including `alyn_resa`, `alloader`, Flutter and bass. The boot/client logs show an A16 Metal device opening, shader compilation, RenderWare initialization, model preregistration and NetGame initialization. Lua filenames describe candidate modules rather than proof of execution. The texture log records lookup misses. The Flutter log shows an ARM64 launcher process and launcher-side errors.
- **Valrise**. The supplied inventory records 78,428,832 bytes, 1,241 entries, and both ARM32 and ARM64 libraries. It lists `libGTASA.so` and no standalone `ValriseCustomVehicles.asi` or Lua file. The inventory cannot establish the vehicle protocol, synchronization behavior, or extension ownership.
