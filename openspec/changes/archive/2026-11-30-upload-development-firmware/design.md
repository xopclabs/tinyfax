# Design

## Context

The printer already stages GitHub release images in the inactive app slot and confirms startup before publishing an outcome. Printer identity and broker credentials live in NVS, outside the app image.

## Goals / Non-Goals

Install one exact signed binary on a selected printer during a live MQTT session. Keep the existing GitHub update path. Do not add offline delivery, transfer resume, per-printer firmware builds, or a permanent P21 driver.

## Decisions

- Embed the common development verification key in firmware with no local opt-in. Keep the private key in SOPS and load it on the developer machine. Sign a manifest covering the image digest, byte count, and target. Keep the upload ID outside the reusable signature and use broker permissions to authorize the recipient.
- Use per-printer upload and acknowledgment topics with non-retained messages. Send one bounded chunk at a time. Acknowledge the next expected offset after writing to flash. Handle duplicate delivery without advancing twice. Abort on disconnect or timeout without selecting the candidate slot.
- Share inactive-slot ownership with GitHub updates. Do not interrupt a transfer to start another one. After the slot is available, consult the broker's current retained release request.
- Verify the complete image before selecting the boot slot. Use the existing local startup gate and retained status topic. Distinguish an upload ID from a release request ID. Do not use build-label equality to skip a development install.
- Bootstrap Carol through existing GitHub OTA. Carry over the paper-free USB battery queries in her bench build and remove the periodic test heartbeat.

## Wire format

The signed bytes are ASCII `tinyfax/development-firmware/v1`, `esp32s3`, the decimal byte count, and the lowercase SHA-256 digest, each terminated by a line feed. The manifest carries a lowercase hex P-256 ECDSA signature in fixed-width `r || s` form.

Every upload frame begins with a one-byte kind and a 36-byte lowercase UUID. Kind 1 carries the JSON manifest. Kind 2 carries a four-byte big-endian offset and up to 4,096 image bytes. Kind 3 has no body and asks the printer to verify and activate the completed upload. The JSON acknowledgment carries `id`, `state`, and `offset`. A printer does not act on retained frames or queue upload data while offline. An abandoned transfer expires after 15 seconds without a newly written chunk.

## Risks / Trade-offs

Every compatible printer trusts the same development signing key. A reusable signed image can be installed again by a developer with access to the target printer, including as a downgrade. Broker acknowledgment alone does not report progress on the printer. A disconnected upload must start again with a new ID.
