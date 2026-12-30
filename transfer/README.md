# Project transfer assets

This folder preserves actual public-safe outputs of the owner's projects rather than only links to the old ChatGPT account.

- `AuraMP-iOS/AuraMP.ipa` is the verified unsigned iOS build (iOS 15+, ARM64).
- `JARVIS-Core/spritesheet-extended.png` is the validated v2 animated avatar.
- `Roblox/` includes cleaned editable source for earlier story projects and Qwen voice-generation source code. Private reference recordings, user-only audio, external animation clips, secrets, and rendered intermediate segments were omitted from the source packages.
- The latest Android stability-test APK, editable JARVIS artwork, Every Excuse Comes True final video and editable scene/source are stored as binary parts to fit transfer constraints. Run `python3 transfer/restore.py` from the repository checkout; files are recreated under `transfer/restored/` and SHA-256 checked.
- The Android APK is a prior release-test build, not the same commit as the current iOS build.
- Game asset packs, passwords, account export, private voice references and personal chat logs are deliberately excluded. The owner must preserve those privately. No GTA data is included.
- Latest source branch: `native/gameplay-controller`; no main merge, no deployment.

Older full video masters (Undo Button and Dad Goes Back to School) are also included in the split backup and restored by the same script. Source bundles are cleaned editable versions rather than all intermediate frames and audio references.

The additional master `In-This-World-My-Power-Is-A-Chicken.mp4` (720×1280, native 60 FPS, 120.13 seconds) is also included in the manifest; all four saved full Shorts masters can be restored.
