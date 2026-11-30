# Print jobs and delivery semantics

The hosted browser renders text and images into a 384-pixel-wide monochrome raster. [`packRaster`](../browser/raster.mjs) writes a two-byte width and two-byte height in big-endian order, then packed rows with the leftmost pixel in the most significant bit and `1` for black. The 65,535-byte raster limit includes the four-byte header. At 384 pixels, that allows 1,365 rows. The browser rejects oversized drafts rather than cropping them.

The browser encrypts the raster separately for each recipient and sends one binary MQTT publication per recipient. ESP-MQTT can deliver fragments of that publication to the firmware callback. This is not a chunk protocol between the browser and printer. [`member_mqtt.c`](../firmware/main/member_mqtt.c) can buffer one pending job in RAM while collecting the publication or waiting for directory records, with a five-second deadline. There is no on-device raster queue that survives restart.

## What success means

| Event | What it proves |
| --- | --- |
| MQTT PUBACK | The broker acknowledged the browser's publication. |
| ESP32 acceptance | Verification and decryption succeeded, raster validation passed, and the replay entry was committed. |
| USB preview | The preview build emitted the accepted raster to the PC, not the P21. |
| Paper output | A physical check confirmed output. No firmware receipt currently proves it. |

The hosted browser identifies unconfirmed publications but does not show a device receipt. The member firmware [verifies the envelope](identity.md) and deduplicates by sender and job ID. Its acceptance record is not a record of successful printing. A retry that creates a new job ID is a new job, even if the draft is identical.

The checked-in message path does not yet route accepted jobs to the P21. Carol's one-shot diagnostics sent bundled images directly over USB; they did not test browser-to-paper delivery. The P21 driver's queue, interrupted-print policy, and physical-output reporting are still open. The planned sender blocklist is not part of the current receive path.
