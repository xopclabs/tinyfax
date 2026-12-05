## ADDED Requirements

### Requirement: Limit the lifetime of Online

The printer SHALL publish retained Online with a lifetime of at most 30 seconds and SHALL renew it while its management MQTT connection is active. The broker SHALL NOT replay Online after its lifetime ends. The Offline Last Will SHALL remain retained without that expiry.

#### Scenario: The broker has not yet detected a power loss

- **WHEN** a printer stops renewing Online and the broker has not published Offline
- **THEN** the last Online publication SHALL expire within 30 seconds of its publication
