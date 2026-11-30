# development-firmware-upload Specification

## Purpose

Developers can test an exact firmware binary on a printer without publishing a GitHub release.

## Requirements

### Requirement: Authorize a development firmware upload

A compatible printer SHALL accept a development firmware upload without local opt-in only through its scoped MQTT topics and with a manifest signed by the configured development key. The manifest SHALL identify the image digest, size, and target. The signature SHALL be reusable across compatible printers. Each attempt SHALL have a unique upload ID.

#### Scenario: Reuse a signed image

- **WHEN** a developer authorized for two compatible printers selects either one
- **THEN** the same signed binary can be uploaded without rebuilding or signing again

#### Scenario: Reject invalid authorization

- **WHEN** a client lacks permission to publish to the selected printer or supplies an invalid signature
- **THEN** the printer SHALL NOT activate the image

### Requirement: Transfer the image during a live session

The CLI SHALL wait for printer acceptance before sending non-retained bounded chunks and SHALL wait for printer acknowledgments before advancing. Duplicate chunks SHALL NOT advance the transfer twice. On disconnect or timeout the upload SHALL abort without changing the selected boot app. Only one update SHALL write to the inactive slot at a time.

#### Scenario: Lose the connection during upload

- **WHEN** the printer or CLI disconnects before the upload is complete
- **THEN** the running image remains selected and a retry requires a new upload ID

#### Scenario: Receive a release request during upload

- **WHEN** a GitHub release request is retained during an upload
- **THEN** the release does not write to the inactive slot concurrently and the printer considers the current retained request after the slot becomes available

### Requirement: Validate activation and report the outcome

The printer SHALL verify the image against the manifest and check target compatibility and image validity before changing boot slots. A fresh upload SHALL permit reinstalling the same binary or installing an older signed binary. Activation SHALL preserve identity and settings and use the existing local boot confirmation and rollback checks. The printer SHALL publish the final outcome and running version with the upload ID on its retained firmware status topic.

#### Scenario: Receive altered image bytes

- **WHEN** the received image does not match the signed manifest
- **THEN** the upload fails and the running image stays selected

#### Scenario: Candidate fails startup

- **WHEN** the candidate does not confirm local startup
- **THEN** the previous app runs and reports rollback for the upload ID after reconnecting
