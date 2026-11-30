# Unspecified interfaces and policies

These gaps must not be filled by treating illustrations elsewhere as fixed contracts. This is a design register, not a task plan.

## Broker and network policy

- flespi plan limits in practice, including maximum publication size, offline queue capacity and behavior during outages.
- Production topic prefix, message versions, and the final ACLs for operations beyond member jobs and enrollment.
- Member removal, key rotation, and stale retained-record cleanup.
- Whether the broker stores a per-recipient queue on the chosen free plan across reconnects and service restarts, and how queue exhaustion is surfaced.

## Job format and USB semantics

- Actual P21 print width, raster row packing, feed semantics, native USB protocol and keepalive parameters. Those values must be taken from the working P21 USB driver code when available.
- Whether production needs a durable raster queue or larger jobs than the current [single-publication format](print-jobs.md) permits.
- Exact failure transitions for incomplete USB printing and reboot; whether ambiguous output is retried, suppressed or offered as manual reprint.

## Cryptographic protocol and enrollment

- Recipient encryption-key authentication and rotation, including whether to accept jobs encrypted to a previous device key.
- Broker-side credential rotation and revocation if a shared browser MQTT credential leaks.

## Device lifecycle and storage

- The production ESP32-S3 variant, PSRAM configuration, print storage layout and capacity. Carol's verified OTA layout is in [Flash and OTA](firmware-and-storage.md).
- How the printer boot/power switch causes a predictable ESP32 restart or AP recovery trigger once permanently wired; power rail current, charging path and brownout behavior.
- Captive-portal behavior across phone operating systems and captive browsers.
- Compatibility rules for future changes to saved data that would prevent an older release from reading it.
- Backup or repair policy if the device decryption key is physically lost or flash is erased. Routine device recovery explicitly does not erase that key.

## Browser and UX

- Recovery after broker credential loss or revocation, distinct from enrolling a replacement browser key.
- Whether sender-facing receipts distinguish accepted-by-broker, accepted-by-printer and USB submission; handling blocked senders and quiet hours if added.

The selected answers should replace the corresponding canonical reference once implemented. Do not copy a complete new specification into this register.
