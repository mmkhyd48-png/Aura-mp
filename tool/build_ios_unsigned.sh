#!/usr/bin/env bash
# Build and package an unsigned device IPA on an authorized Apple SDK host.
# No signing, account enrollment, upload, billing or CI trigger is performed.
set -euo pipefail
cd "$(dirname "$0")/.."
if [[ "$(uname -s)" != Darwin ]]; then
  echo "Cannot build an iOS IPA: macOS with Xcode and the iPhoneOS SDK is required." >&2
  exit 2
fi
for tool in flutter xcodebuild xcrun lipo ditto shasum; do
  command -v "$tool" >/dev/null || { echo "Missing required tool: $tool" >&2; exit 2; }
done
xcodebuild -version
xcrun --sdk iphoneos --show-sdk-version
flutter --version
python3 tool/ios_source_audit.py
flutter pub get
# Let Flutter resolve its generated Swift package/plugins and build settings.
# The command produces the unsigned device .app, not an installable app.
flutter build ios --release --no-codesign 2>&1 | tee build-ios.log
app="$PWD/build/ios/iphoneos/Runner.app"
test -f "$app/Runner"
test -f "$app/Info.plist"
file "$app/Runner"
test "$(lipo -archs "$app/Runner")" = arm64
mkdir -p build/export
staging="$(mktemp -d)"
trap 'rm -rf "$staging"' EXIT
mkdir "$staging/Payload"
ditto "$app" "$staging/Payload/Runner.app"
ditto -c -k --sequesterRsrc --keepParent "$staging/Payload" build/export/Runner.ipa
unzip -tq build/export/Runner.ipa
shasum -a 256 build/export/Runner.ipa | tee build/export/Runner.ipa.sha256
echo 'Unsigned ARM64 iOS IPA created. Personal device signing/provisioning and gameplay testing are still required.'
