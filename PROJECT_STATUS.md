# Aura MP project status

## Current phase

Phases 1–3 baseline audit and reference screening complete. Phase 4 started with an independently implemented portable IMG v2 directory reader. This milestone delivers asset indexing only.

## Completed and verified

- Audited the existing Flutter launcher and both platform bridges. Server queries, external client launch, file import and ZIP download remain launcher features. The repository has no in-process gameplay engine or multiplayer client.
- Reviewed the three reference inventories and four supplied logs. See [Dependencies](DEPENDENCIES.md) and [License audit](LICENSE_AUDIT.md). Raw logs and reference archives are kept out of Git.
- Added a C++17 resource library under `native/` with case-insensitive IMG lookup, sector metadata, malformed-directory checks, and synthetic fixtures. Added CMake and a native CI workflow.
- Host GCC Release CMake/CTest and a warnings-as-errors UBSan build passed. NDK Clang cross-compiled the static library for Android ARM64/API 24. Mobile application packages were not rebuilt for this milestone.

## Build baseline

The prior Android debug APK was built locally. The prior GitHub run produced an unsigned iOS 1.0.0+1 IPA and its contents were verified. The Android release job stopped at a missing `sdkmanager`. See [test results](TEST_RESULTS.md) for the evidence and pending checks.

## Changed files

`native/`, `.github/workflows/native-checks.yml`, and the development documents. Flutter launcher code and platform bridges are untouched in this checkout.

## Blockers and next task

No buildable, authorized iOS engine was established by the audit. SA-MP and MTA gameplay, documented Valrise integration, and physical-device acceptance remain pending. See [Blockers](BLOCKERS.md).

**Next**: implement a bounded RenderWare chunk iterator for a user-provided DFF entry, test its header and nested-range validation on synthetic fixtures, then use its mesh data as the input contract for the first native Metal rendering surface.
