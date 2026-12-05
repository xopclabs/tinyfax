# Proposal

## Why

A P21 USB write failure can leave Carol online over MQTT but unable to print until power is cycled.

## What Changes

Retry P21 USB recovery using paper-free probes without rebooting the ESP32. Resume delivery once the printer is ready. Do not retry a print whose USB submission already started and failed.

## Capabilities

### New Capabilities

- `p21-usb-recovery`: Recover the P21 transport after a write failure without rebooting.

### Modified Capabilities

## Impact

Changes the ESP32 P21 driver and its readiness transitions. Browser UI, charging hardware, and broker retention policy are out of scope.
