# Proposal

## Why

Paper requires a separate field to change text and gives users no control over how photos become black and white. An enrolled sender also gives members no way to find the printer's enrollment controls.

## What Changes

- Edit text directly on Paper and keep formatting controls in the inspector.
- Dither new images by default and let users turn dithering off or adjust image tone per image.
- Link from enrolled sender Settings to the member's local printer Settings to enroll another browser.

## Capabilities

### New Capabilities

None.

### Modified Capabilities

- `browser-sender`: Direct text editing, image controls, and a link to printer Settings for enrollment.

## Impact

Changes the hosted browser editor, raster rendering, and Settings. No change to firmware, printer density, MQTT, job format, or enrollment authority.
