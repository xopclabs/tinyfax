# Design

## Context

Signed OTA can update a connected printer but does not clear setup state. Clearing Wi-Fi ends the current remote session. The first-run hotspot is the recovery path.

## Goals / Non-Goals

- One administrator command runs the reset without local interaction.
- Preserve the permanent member identity and broker credentials. Do not add a remote flash erase or credential rotation feature.

## Decisions

- Use a nonretained MQTT request with a unique ID and a short deadline. Authorize the reset administrator to publish only to managed reset request topics. A printer can subscribe only to its own request and publish only its own reset response under the added rules. Enrolled browsers have neither permission.
- Persist an in-progress reset marker before changing broker or local state. Stop new enrollment and name publication while it is active. Publish an empty approved-key list and clear the retained name override. Wait for broker acknowledgment of both before proceeding.
- Record the point at which the reset can finish without MQTT. Publish a matching acknowledgment before using the persisted marker to erase mutable setup keys and reboot. If power fails, resume the persisted operation rather than resuming first-run setup halfway through a reset. Keep a completed request marker outside the cleared setup keys. Reject stale requests against synchronized time.
- Keep the existing member identity, encryption key, replay records, and MQTT credentials. The new firmware must already be running and connected to accept the command. Do not retain or queue an ordinary reset for an offline device.

## Risks / Trade-offs

- Acknowledgment means the printer committed to clearing settings, not that the hotspot or printed sheet works. If it cannot reconnect after reset, someone must recover it locally.
- A broker or power outage during the operation can prevent a reply. The tool reports the timeout without claiming the printer stayed configured or finished resetting.
