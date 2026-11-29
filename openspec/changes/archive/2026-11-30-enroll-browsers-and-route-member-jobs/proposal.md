# Proposal

## Why

The bench sender and receiver use fixed member identities and manually approved browser keys. The printer-free demo needs to exercise the same membership, enrollment, and job authorization path that a printer will use.

## What Changes

- Provision members with separate device and browser credentials. Route jobs to one inbox per member and use the same path for self-send.
- Serve the Tinyfax interface on the printer, with guided Wi-Fi, PIN, and browser setup and PIN-free hotspot recovery.
- Show a paper-free setup card over USB with QR codes for joining the hotspot and opening Settings.
- Enroll and revoke browser signing keys through the member's ESP32.
- Resolve senders from a live directory rather than receiver firmware constants. Keep the signed, encrypted job format and USB preview output.

## Capabilities

### New Capabilities

- `member-enrollment`: Member provisioning, local Settings access, and browser enrollment and revocation.

### Modified Capabilities

- `mqtt-job-transport`: One inbox per member and role-based broker permissions for signed jobs.
- `secure-print-jobs`: Verify jobs against membership and approved-key records synchronized on the receiver's current connection.
- `browser-sender`: Restore enrolled identities, discover new members, allow self-send, and report unconfirmed sends without an acknowledgment banner.

## Impact

Changes span broker provisioning, device firmware and storage, the hosted sender, and local printer Settings. Existing bench devices need initial migration. Subsequent admissions require no changes to existing devices or browsers. Printing and per-browser MQTT credential issuance are out of scope.
