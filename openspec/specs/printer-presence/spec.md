# printer-presence Specification

## Purpose
Let enrolled browsers see whether each member's printer is connected to MQTT without exposing operational diagnostics.

## Requirements

### Requirement: Publish printer connection state

The printer SHALL expose its management MQTT connection state independently of the print inbox and attached printer mechanism. Connection state SHALL converge after clean disconnect, unexpected loss detected by the broker, and reconnect.

#### Scenario: Controller is online without a P21

- **WHEN** a printer connects to management MQTT without a P21 attached
- **THEN** its presence SHALL become Online

#### Scenario: Connection is lost and returns

- **WHEN** the broker detects that a printer's management connection is gone
- **THEN** its presence SHALL become Offline until the printer reconnects

### Requirement: Limit the lifetime of Online

The printer SHALL publish retained Online with a lifetime of at most 30 seconds and SHALL renew it while its management MQTT connection is active. The broker SHALL NOT replay Online after its lifetime ends. The Offline Last Will SHALL remain retained without that expiry.

#### Scenario: The broker has not yet detected a power loss

- **WHEN** a printer stops renewing Online and the broker has not published Offline
- **THEN** the last Online publication SHALL expire within 30 seconds of its publication

### Requirement: Limit presence access

An enrolled browser SHALL be able to read presence for all current members and SHALL NOT be able to publish presence. A printer SHALL NOT be able to set another member's presence. Browser-readable presence SHALL contain no operational diagnostics.

#### Scenario: Browser attempts to set presence

- **WHEN** a browser credential attempts to publish a member's presence
- **THEN** the broker SHALL deny the publication
