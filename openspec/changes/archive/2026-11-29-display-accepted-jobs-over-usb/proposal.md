# Proposal

## Why

The printer-free demo needs to show what the recipient's ESP32 accepted and which checks it performed. A serial listener can display the accepted raster without adding a printer or moving decryption to the PC.

## What Changes

- Add a test firmware mode that reports actual job processing stages and hands accepted pixels to the PC over USB serial.
- Add a Linux CLI that verifies the transfer, writes a temporary PNG, and displays it inline through Kitty's graphics protocol.

## Capabilities

### New Capabilities

- `usb-job-preview`: Live progress and raster display for the printer-free demo.

### Modified Capabilities

None.

## Impact

The ESP32 keeps its decryption key. The browser, broker configuration, and secure job format stay unchanged. The CLI needs serial access and `kitten icat` for inline images, not broker credentials. This is a test tool, not an inbox or delivery queue.
