# Proposal

## Why

The administrator needs to return a printer to first-run setup without connecting it to a PC or asking someone at the printer to approve the reset.

## What Changes

- Add an unattended, per-printer reset command to the administrator tools.
- Clear setup state and browser approvals without changing the printer's permanent identity.
- Report what the printer acknowledged before it disconnects.

## Capabilities

### New Capabilities

- `remote-settings-reset`: Reset one reachable printer to first-run setup through MQTT.

### Modified Capabilities

None.

## Impact

Printer firmware, administrator tooling, MQTT permissions, and stored setup state. Full device erasure and credential rotation are out of scope.
