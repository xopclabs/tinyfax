## 1. Sign and authorize uploads

- [x] 1.1 Define the manifest encoding and implement signing and verification. Keep the private key in SOPS and embed only the public key.
- [x] 1.2 Extend per-printer ACL tooling for uploads and acknowledgments. Verify live broker isolation from browsers and other printers.

## 2. Transfer and activate images

- [x] 2.1 Implement the CLI and printer protocol for acceptance, bounded chunk acknowledgments, duplicate delivery, and session abort.
- [x] 2.2 Share inactive-slot ownership with GitHub updates. Validate staged images and reconcile retained upload outcomes after boot confirmation or rollback.

## 3. Verify on Carol

- [x] 3.1 Bootstrap the bench image through the existing GitHub path. Preserve paper-free P21 battery queries and remove the periodic test heartbeat.
- [x] 3.2 Verify an upload without a GitHub release, reinstall, downgrade, rejected signature and corrupted image, interruption, rollback, retained outcome, preserved setup, and continued GitHub OTA. Record conditions, outcomes, and gaps in `results.md`. Update the roadmap after verification.
