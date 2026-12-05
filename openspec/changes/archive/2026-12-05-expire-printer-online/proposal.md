# Proposal

## Why

Carol remained Online at the broker for over a minute during a power-off observation. A saved Online message needs an expiry independent of the broker's disconnect detection.

## What Changes

- Renew Online while management MQTT is connected. Keep the Offline Last Will.
- Show Unknown when Online expires without a replacement. Keep presence independent of send and print readiness.

## Capabilities

### New Capabilities

None.

### Modified Capabilities

- `printer-presence`: Publish Online with a bounded lifetime.
- `browser-sender`: Expire Online even while the sender stays connected.

## Impact

ESP32 management MQTT, the flespi retained presence topic, and the People badges. No topic or ACL changes.
