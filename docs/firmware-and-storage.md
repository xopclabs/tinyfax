# Firmware storage and OTA

Carol uses the 4 MiB ESP32-S3 layout in [`firmware/partitions.csv`](../firmware/partitions.csv). That layout preserves the original NVS region and adds two app slots and OTA selection data. Migrating from the single-app layout requires USB.

## Permanent and mutable data

A printer's MQTT device credentials, stable member/device ID and encryption private key survive normal boots, Wi-Fi changes, browser enrollment/revocation and application OTA. The key is created only when a device is intentionally provisioned as a new identity. If an existing identity fails to load, firmware must report/recover from an identity error, **not** silently generate a replacement decryption key.

The intended logical storage domains are:

| Domain | Contents | Update behavior |
| --- | --- | --- |
| Permanent identity | Member/device ID, printer MQTT secret, encryption key and key ID | Preserved; no routine erase |
| Mutable settings | Home Wi-Fi, local management authorization, blocklist, device preferences | Preserved; migrations need schema compatibility |
| Print state | Stored or partially received jobs, completed/recent IDs | Preserved according to print queue policy |
| Firmware A/B | Two executable app images | Only inactive slot overwritten during OTA |
| OTA selection data | Boot choice and rollback state | Managed by ESP-IDF OTA |

Separate NVS areas for identity and mutable settings, plus a small filesystem/partition for print state, were proposed. The exact layout, encryption-at-rest policy and NVS initialization strategy are open. The replay store supports 64 live records and writes one NVS slot per acceptance. It loads the previous replay blob as a baseline and overlays individual slots. Raster contents are not part of those records. Firmware that reads only the old blob also rejects the new 48-hour envelope lifetime. Roll back the sender and receiver together; the old receiver will not print these envelopes.

Plain NVS is not protection against physical flash extraction. A full flash erase can destroy the permanent decryption key and invalidate broker-queued ciphertext; there is no agreed key recovery/backup procedure.

## Application OTA

The administrator can publish a retained update request for one printer with [`tools/firmware-update.cjs`](../tools/firmware-update.cjs). A request names an exact release tag. The printer does not accept a download URL from MQTT or look for the latest release. It downloads `tinyfax-esp32s3.bin` from the configured GitHub repository into the inactive app slot. The downloader verifies HTTPS for the initial request and each redirect. The firmware checks the image, target, and embedded release tag. There is no separate release signature. People who can publish assets in the configured repository can supply firmware.

The printer reports its running version and the last request outcome on its retained status topic. An exact match reports `already_running`. A missing or invalid asset reports `failed`. A transient download error keeps the current app running and retries with backoff. An administrator can request a downgrade to a release that can read the printer's saved data.

The bootloader rolls back if the candidate fails to confirm startup. The candidate must load identity and settings and start local recovery Settings within 20 seconds. Confirmation does not require MQTT or a P21. The printer reports `installed` only after marking the candidate boot valid. If the previous app returns, it reports `rolled_back`. Rollback restores the app, not NVS. Releases must keep saved data readable by the previous app.

Build the release asset with [`tools/build-firmware-release.sh`](../tools/build-firmware-release.sh) in the ESP-IDF environment. Use the same tag in the build and in GitHub Releases. See the [ESP32-S3 OTA reference](https://docs.espressif.com/projects/esp-idf/en/stable/esp32s3/api-reference/system/ota.html) for the bootloader's app confirmation and rollback states.

## Development firmware upload

[`tools/firmware-upload.cjs`](../tools/firmware-upload.cjs) sends one signed binary to a selected printer over MQTT without publishing a release. It reads a scoped developer credential and the development signing key from standard input as JSON fields `developer` and `private_key`. Keep both secrets in SOPS. The firmware contains only the shared public verification key. The signature covers the exact image digest, size, and target. It is reusable across compatible printers; broker permissions determine which printers a developer can target.

The CLI waits for printer acceptance before sending chunks and waits for a printer acknowledgment after each write. It reports the result only after reading the matching upload ID on the firmware status topic. A timeout or disconnect before activation leaves the running app selected and requires a new upload ID. Reinstall and downgrade are allowed. GitHub requests and development uploads share the inactive slot and the same local startup checks.

## Flash and memory limits

The target is a low-cost ESP32-S3 SuperMini, possibly a 4 MB flash part without PSRAM. A/B OTA, USB, Wi-Fi, MQTT/TLS, the local server, cryptography and print storage must all fit on the actual board. Two large app slots leave comparatively little file storage. Partition sizing and free heap still need verification on the integrated appliance firmware.

Receiving a long raster in bounded chunks is preferred over holding the whole image in internal RAM. PSRAM can simplify buffering but is not a functional requirement of the architecture. The print queue may rely partly on broker session storage; it still needs a bounded local lifecycle as defined in [print jobs](print-jobs.md).

A normal app OTA does not change the bootloader or partition-table boundaries. Changing partition offsets after provisioning can destroy the identity partition and requires a separate migration/recovery design.
