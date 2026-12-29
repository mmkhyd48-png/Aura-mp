# Encrypted Aura MP game-data backup

This directory holds authenticated AES-256-GCM ciphertext for the maintainer's previously supplied and converted game data. It is a personal backup for account migration, not a public asset distribution or license grant. Raw game data and its recovery key are **not** in Git. The recovery key must be downloaded privately before closing the old account.

To restore, use the authentic complete branch, provide the private key file, and run `python3 transfer/encrypted-game-data/restore_game_packs.py /path/to/AuraMP-Game-Backup-Recovery-Key.txt`. Install Python's `cryptography` package locally if needed. The program authenticates each part and verifies each complete original ZIP's SHA-256.

Expected: Part 1, Part 2, Paths. **Complete:** all 84 encrypted parts were uploaded and their Git blob hashes matched. All three original ZIPs passed local authenticated round-trip reconstruction. Do not commit the restored packs or recovery key.
