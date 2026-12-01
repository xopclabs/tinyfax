# Proposal

## Why

The hosted browser sends authorized jobs to the ESP32, and Carol has printed bundled test images over USB. Connect those paths so a browser message comes out on paper without a PC.

## What Changes

- Add a P21 USB host driver with paper-free idle keepalive and automatic reconnection.
- Submit validated jobs in arrival order with a bounded RAM queue sized using measurements on Carol.
- Report USB submission outcomes through administrator-only MQTT diagnostics. Browser feedback remains unchanged.
- Leave durable queuing, interruption recovery across reboot, and charging validation out of scope.

## Capabilities

### New Capabilities

- `p21-printing`: Submit secure raster jobs to the attached P21 and report submission outcomes.

### Modified Capabilities

## Impact

The change affects the ESP32 application, its USB build configuration, and P21 diagnostic topic permissions. The encrypted job format and paper-free USB preview build remain supported.
