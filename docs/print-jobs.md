# Print jobs and delivery semantics

The hosted browser renders text and images into a 384-pixel-wide monochrome raster. [`packRaster`](../browser/raster.mjs) writes a two-byte width and two-byte height in big-endian order, then packed rows with the leftmost pixel in the most significant bit and `1` for black. The 65,535-byte raster limit includes the four-byte header. At 384 pixels, that allows 1,365 rows. The browser rejects oversized drafts rather than cropping them.

The browser encrypts the raster separately for each recipient and sends one binary MQTT publication per recipient. ESP-MQTT can deliver fragments of that publication to the firmware callback. This is not a chunk protocol between the browser and printer. The P21 build holds small jobs in RAM and spools fragmented ciphertext across spare flash and RAM. It authenticates and validates the whole job before streaming raster bytes to USB. There is no local raster queue that survives restart. See [MQTT transport](mqtt.md) for when the broker delivers queued jobs.

## What success means

| Event | What it proves |
| --- | --- |
| MQTT PUBACK | The broker acknowledged the browser's publication. |
| ESP32 acceptance | Verification and decryption succeeded, raster validation passed, and the replay entry was committed. |
| USB preview | The preview build emitted the accepted raster to the PC, not the P21. |
| Paper output | A physical check confirmed output. No firmware receipt currently proves it. |

The hosted browser identifies unconfirmed publications but does not show a device receipt. The member firmware [verifies the envelope](identity.md) and deduplicates by sender and job ID. Its acceptance record is not a record of successful printing. A retry that creates a new job ID is a new job, even if the draft is identical.

P21 firmware commits acceptance before USB submission. It does not automatically retry accepted jobs, even if USB submission fails. Administrator diagnostics distinguish completed and interrupted USB submissions. Neither outcome proves what came out on paper.
