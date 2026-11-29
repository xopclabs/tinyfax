# Proposal

## Why

A fresh browser must be able to open Tinyfax on the same phone used to set up a printer. The development sender runs on localhost and serves its MQTT dependency through a local Node server.

## What Changes

- Package and deploy the sender as static HTTPS assets on GitHub Pages.
- Guide a fresh browser to enroll through printer Settings. Remove manual bench controls and mock readiness and counts from the hosted sender.
- Verify that the hosted sender loads and connects to the broker. Use its URL for Carol's enrollment; the owner walkthrough remains in `enroll-browsers-and-route-member-jobs`.

## Capabilities

### New Capabilities

None.

### Modified Capabilities

- `browser-sender`: Static hosting, the enrollment entry point, and the People list presented by the hosted sender.

## Impact

Changes affect sender packaging, deployment, first-visit Settings, and People. The Pages artifact contains no credential or device configuration. Printer setup, signing-key authorization, revoked-browser recovery, and the physical printer driver are outside this change.
