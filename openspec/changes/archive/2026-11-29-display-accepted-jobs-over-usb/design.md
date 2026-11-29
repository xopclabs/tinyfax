# Design

## Context

`firmware/main/secure_job.c` verifies and decrypts jobs and computes the pixel hash. `firmware/main/secure_receiver.c` records accepted IDs for duplicate detection. The ESP32 USB Serial/JTAG console already carries diagnostics. The preview attaches to the receiver after acceptance without changing job routing or authorization.

## Goals / Non-Goals

**Goals:** Report actual processing progress and display the accepted raster on Linux.

**Non-Goals:** Change the network protocol, retain a display queue, or implement printing.

## Decisions

- Enable preview records only in an explicit test build. Emit stage records at the checks they describe. Hand off validated pixels only after the receiver records acceptance. Treat display or serial failures separately from job acceptance.
- Use a versioned line prefix distinct from console logs. Include a transfer identifier and a stage or rejection reason. Frame each accepted raster with a start record containing the accepted job ID, dimensions, packed pixel length, and SHA-256, followed by bounded numbered Base64 data lines and an end record. Use the existing SHA-256 convention over packed pixels. Discard mismatched, incomplete, oversized, or out-of-order transfers. Use bounded USB writes so a missing listener cannot stall receipt indefinitely.
- Use the Linux USB identity in `/dev/serial/by-id` rather than a transient `ttyACM` number. Do not fall back to a different device after disconnect. Ignore untagged console output and clear in-flight state on disconnect.
- Create PNGs in a private temporary directory. Run `kitten icat` without a shell and stream the PNG to the terminal. Bound the display attempt. Print the temporary PNG path when inline display is unavailable.

## Risks / Trade-offs

- Console output or a disconnect can interrupt a transfer. The listener checks framing and the pixel hash before creating a PNG. No replay is available.
- PNGs contain private message contents. Restrict file access to the listener's user and remove its temporary directory on normal exit.
