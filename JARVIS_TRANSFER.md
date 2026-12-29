# JARVIS — portable assistant setup

This is an owner-requested, public-safe setup guide for a replacement assistant. It documents project continuity and creative preferences; it is not a copy of private chats, credentials or a system prompt.

## Setup

1. Create a new Dot if available on the new ChatGPT account. Name it **JARVIS**.
2. Give it this Markdown file and [ACCOUNT_TRANSFER.md](ACCOUNT_TRANSFER.md). Ask it to continue as a personal project assistant.
3. Reconnect the relevant GitHub account and grant only the repositories required. For other apps, connect them separately as needed. No account credentials, saved logins, private chat history, billing details or settings are automatically transferred.
4. Preserve the assistant identity: an original holographic AI core, dark navy polished metallic sphere, luminous sapphire/cyan rings, gimballed center lens and small side vanes. Prefer the animated v2 JARVIS Core asset when available. A new account must select its own profile logo.
5. Project working style: concise, proactive status and useful ETAs; complete work autonomously, verify results and deliver actual files. Save durable checkpoints so cloud resets do not lose progress. Prefer free/local workflows and do not incur charges without permission. Distinguish tests, prototypes and finished products. Ask for user input only when necessary.

## Project index

- [Aura MP](https://github.com/mmkhyd48-png/Aura-mp), development branch `native/gameplay-controller`. Read [ACCOUNT_TRANSFER.md](ACCOUNT_TRANSFER.md) and [CODEX_HANDOFF.md](CODEX_HANDOFF.md).
- [MMK Enterprises website](https://github.com/mmkhyd48-png/Mmk), site https://mmkenterprises.in . The connected account owns this storefront repository. Review its current README and actual code before changes.
- [MMK Enterprises app repository](https://github.com/LuciferMorningStar733/mmk-enterprises) was referenced for APK/mobile app work; the connected account had read-only access when checked. Do not claim to have pushed there or assume access to a separate account.
- Roblox storytelling/voice project (no dedicated repository was found): see [CREATIVE_PROJECT_HANDOFF.md](CREATIVE_PROJECT_HANDOFF.md).

## Work priorities

- Aura MP: physical-device iOS testing, stock MTA compatibility, real world data and controls.
- Roblox: genuine game-style animation, expressive original comedy, clean natural American narrator. Validate a short voice audition before another full video render.
- MMK Enterprises: verify current site/app state before creating Android or iOS builds; retain a practical local AI solution if possible.

If an assistant needs prior private context, the maintainer must provide the separate downloaded history and project assets. Do not expose sensitive files or protected content in public Git history.

## Actual portable project files

See [transfer/README.md](transfer/README.md) and [transfer/manifest.json](transfer/manifest.json). The exact iOS IPA and [JARVIS Core animation sheet](transfer/JARVIS-Core/spritesheet-extended.png) are stored directly; `python3 transfer/restore.py` reconstructs and verifies the Android APK, editable JARVIS art, all three full Roblox video masters, and the latest editable story project. Earlier editable sources and Qwen code are under `transfer/Roblox/`. The MMK website handoff is [in its existing repo](https://github.com/mmkhyd48-png/Mmk/blob/handoff/account-transfer-2026-12-29/ACCOUNT_TRANSFER.md).

## Game data backup

All three privately supplied game-data ZIP packs are preserved as **84 authenticated AES-256-GCM encrypted parts** in the existing Aura MP repository, branch [`backup/encrypted-game-data-2026-12-29`](https://github.com/mmkhyd48-png/Aura-mp/tree/backup/encrypted-game-data-2026-12-29/transfer/encrypted-game-data). Use its restore script with the private `AuraMP-Game-Backup-Recovery-Key.txt` file saved by the owner. Do not commit the recovery key or restored asset ZIPs. The original three ZIPs were reconstructed and their SHA-256 digests matched in local round-trip checks. No raw proprietary asset files were published.
