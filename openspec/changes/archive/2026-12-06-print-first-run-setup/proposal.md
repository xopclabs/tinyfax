# Proposal

## Why

A new owner needs a way to reach setup without instructions from the administrator. The owner should choose the name other members see in People.

## What Changes

- Print a setup sheet with Wi-Fi and Settings QR codes on each eligible boot until the printer first connects to home Wi-Fi.
- Ask for the owner's display name before Wi-Fi setup and show it in everyone's People list once the printer reaches MQTT.
- Test an initial setup reset on the ESP32 previously used as Alice without erasing its permanent identity.

## Capabilities

### New Capabilities

None.

### Modified Capabilities

- `member-enrollment`: Collect the owner name and print first-run setup instructions.
- `browser-sender`: Show the owner's display name for an admitted member.

## Impact

Printer Settings, P21 output, member MQTT permissions, and the People list. Admission and browser enrollment authority do not change.
