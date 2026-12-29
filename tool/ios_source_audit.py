#!/usr/bin/env python3
"""Portable source/preflight check; deliberately not an Apple SDK build."""
from pathlib import Path
import plistlib
import re
import sys

ROOT = Path(__file__).resolve().parents[1]
project = (ROOT / "ios/Runner.xcodeproj/project.pbxproj").read_text()
# All C/C++ sources listed in the shared engine libraries must be source
# phase members of Runner. Optional Lua is excluded until enabled on iOS.
cmake = (ROOT / "native/CMakeLists.txt").read_text()
shared = []
for target in ("aura_resources", "aura_asset_discovery", "aura_world",
               "aura_network", "aura_opensa_physics", "aura_opensa_environment",
               "aura_opensa_audio"):
    match = re.search(r"add_library\(" + target + r" STATIC\s+([^)]*)\)", cmake)
    if not match:
        sys.exit(f"Missing CMake target {target}")
    shared.extend(match.group(1).split())
expected = {"../native/" + path for path in shared} | {
    "../native/platform/ios/mesh_preview_metal.mm",
    "../native/platform/ios/resource_transport.mm",
    "../native/platform/ios/graphics_settings_panel.mm",
    "Runner/ModelPreview.mm", "AppDelegate.swift", "SceneDelegate.swift",
}
phase = re.search(r"97C146EA1CF9000F007C117D /\* Sources \*/ = \{(.*?)\n\s*\};",
                  project, re.S)
if not phase:
    sys.exit("Cannot identify Runner Sources build phase")
build_members = set(re.findall(r"\b([A-F0-9]{24})\b", phase.group(1)))
refs = {}
for identifier, body in re.findall(r"(?m)^\s*([A-F0-9]{24})[^\n]*? = \{(isa = PBXFileReference;[^\n]*)", project):
    path = re.search(r'\bpath = (?:"([^"]+)"|([^;]+));', body)
    if path:
        refs[identifier] = path.group(1) or path.group(2)
sources = set()
for build_id, ref in re.findall(r"(?m)^\s*([A-F0-9]{24})[^\n]*? = \{isa = PBXBuildFile; fileRef = ([A-F0-9]{24})", project):
    if build_id in build_members and ref in refs:
        sources.add(refs[ref])
missing = sorted(expected - sources)
if missing:
    sys.exit("Missing Xcode Runner source membership: " + ", ".join(missing))
for path in expected:
    full = ROOT / "ios" / path
    if path.endswith(".swift") and "/" not in path:
        full = ROOT / "ios/Runner" / path
    if not full.is_file():
        sys.exit(f"Missing source file: {full}")
required_frameworks = ("Metal", "MetalKit", "AVFoundation", "UIKit")
flags = re.findall(r"OTHER_LDFLAGS = \((.*?)\);", project)
if len(flags) < 3 or any(not all(f'"{f}"' in value for f in required_frameworks) for value in flags):
    sys.exit("Runner framework settings incomplete")
if 'IPHONEOS_DEPLOYMENT_TARGET = 15.0;' not in project:
    sys.exit("Expected iOS 15.0 deployment target")
if 'SUPPORTED_PLATFORMS = "iphoneos iphonesimulator";' not in project:
    sys.exit("Missing simulator build target")
with (ROOT / "ios/Runner/Info.plist").open("rb") as f:
    info = plistlib.load(f)
for k in ("UIFileSharingEnabled", "LSSupportsOpeningDocumentsInPlace"):
    if info.get(k) is not True:
        sys.exit(f"Missing folder import setting: {k}")
if not info.get("NSLocalNetworkUsageDescription"):
    sys.exit("Missing local network permission description")
app = (ROOT / "ios/Runner/AppDelegate.swift").read_text()
if "targetEnvironment(simulator)" in app or app.count("MTLCreateSystemDefaultDevice()") != 2:
    sys.exit("Metal availability must be checked at runtime instead of excluding simulator")
for entrypoint in ("gameDirectoryReady", "gameDirectoryValidationError", "playServer",
                   "playWorld", "playGameDirectory", "preview", "previewWorld"):
    if f'"{entrypoint}"' not in app:
        sys.exit(f"Missing Flutter iOS channel method: {entrypoint}")
print(f"PASS: {len(expected)} Runner source memberships, framework settings, plist, and Flutter bridge entrypoints (source-only).")
