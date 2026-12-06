# remote-settings-reset Specification

## Purpose
Let the administrator return a network-connected printer to first-run setup without interaction at the printer.

## Requirements

### Requirement: Authorize a per-printer reset

Only an authorized reset administrator SHALL be able to request a reset for the target printer. The printer SHALL reject a stale or malformed request before changing any state. A valid request SHALL run without a PIN, local confirmation, or a second administrator command.

#### Scenario: An enrolled browser tries to reset a printer

- **WHEN** an enrolled browser publishes to a reset request topic
- **THEN** the broker SHALL deny the publication

### Requirement: Reset settings without erasing identity

The printer SHALL clear saved Wi-Fi, PIN, display name, setup progress, and browser approvals. It SHALL revoke the broker-visible approvals and remove the display-name override before discarding Wi-Fi. The reset SHALL preserve membership, MQTT credentials, and the existing device encryption key.

#### Scenario: Reset a configured printer

- **WHEN** the target receives a valid reset request
- **THEN** it discards setup state, reboots into first-run setup, and uses the same member ID and device key

#### Scenario: A previously completed request is delivered again

- **WHEN** the printer receives a duplicate request after new setup has started
- **THEN** it SHALL NOT reset settings again

### Requirement: Report the reset boundary accurately

The administrator tool SHALL distinguish acknowledgment from a timeout. It SHALL NOT report that first-run setup is available based only on a broker receipt or on the printer going offline.

#### Scenario: Acknowledged request disconnects the printer

- **WHEN** the reset reaches the step that discards Wi-Fi
- **THEN** the printer SHALL send an acknowledgment before disconnecting and the administrator tool SHALL report the acknowledged state without claiming to have verified setup
