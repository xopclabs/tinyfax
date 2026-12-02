# Proposal

## Why

The broker can deliver queued jobs before the P21 finishes starting, and the ESP32 can discard them. Leave jobs with the broker until the appliance can process them.

## What Changes

- Connect the persistent job inbox only when the P21 is ready. Keep device management connected separately.
- Target 48 hours for the broker session and signed job validity. Qualify broker limits before deployment.
- Drain backlogs at the appliance's processing rate and increase persistent duplicate detection capacity.

## Capabilities

### New Capabilities

### Modified Capabilities

- `mqtt-job-transport`: Readiness-gated inbox, offline retention, and bounded delivery.
- `secure-print-jobs`: Longer signed validity and persistent replay capacity.

## Impact

Changes the hosted browser encoder, ESP32 MQTT and replay storage, and broker qualification. Requires the P21 printing change as a baseline. No pre-setup inbox, durable local raster queue, automatic retry after acceptance, or sender-facing print receipt.
