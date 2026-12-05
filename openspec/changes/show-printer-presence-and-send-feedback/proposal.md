# Proposal

## Why

People does not show which printers are online. A successful send leaves the draft on Paper and gives no visible confirmation.

## What Changes

- Show MQTT presence on each People row, including the enrolled member.
- Animate Send while publications are pending. Show a brief checkmark and clear Paper if the broker acknowledges at least one recipient. Preserve the draft if none are acknowledged.
- Measure presence refresh before choosing the cutoff for displaying cached state.

## Capabilities

### New Capabilities

- `printer-presence`: Member-scoped printer connection status for enrolled browsers.

### Modified Capabilities

- `browser-sender`: Show presence in People and confirm broker acknowledgment on Paper.

## Impact

Changes the sender, printer management MQTT connection, and broker permissions. Printer Settings, administrator telemetry, hosting, and print receipts are out of scope.
