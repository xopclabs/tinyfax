# Proposal

## Why

Bench firmware changes should not require a public GitHub release for every build.

## What Changes

- Upload a signed binary interactively over MQTT to one printer.
- Preserve the GitHub release path and the existing boot confirmation and rollback behavior.
- Keep Carol's paper-free battery queries in her first bench image without the periodic test heartbeat. The permanent P21 driver is separate.

## Capabilities

### New Capabilities

- `development-firmware-upload`: Interactive, per-printer upload of signed development firmware.

### Modified Capabilities

None.

## Impact

The change affects firmware slot ownership, MQTT permissions, developer tooling, and signing key management. It does not change printer provisioning, member names, or the GitHub release trust policy.
