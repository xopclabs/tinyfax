# Proposal

## Why

An administrator needs to update a printer in another household without USB access. Verify that an update preserves identity and setup before adding physical printing.

## What Changes

- Migrate Carol to a two-slot app layout over USB without erasing her saved data.
- Let the administrator request an exact GitHub release tag per printer through retained MQTT. Fetch the firmware from the configured repository over verified HTTPS.
- Confirm local startup or roll back. Publish the outcome and running version over MQTT.

## Capabilities

### New Capabilities

- `firmware-updates`: Administrator-requested app updates, boot confirmation, rollback, and outcome reporting.

### Modified Capabilities

None.

## Impact

Affects firmware partitions, startup, MQTT permissions, and release tooling. The configured GitHub repository and HTTPS replace separate release signatures as the trust policy. Updates to the bootloader and partition table over Wi-Fi, automatic release discovery, and migration of Alice and Bob are out of scope.
