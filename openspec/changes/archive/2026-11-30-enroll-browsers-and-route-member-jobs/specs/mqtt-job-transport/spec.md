# Spec Delta

## ADDED Requirements

### Requirement: Route signed jobs to member inboxes

The broker SHALL accept non-retained QoS 1 job publications from enrolled browser credentials on `to/<recipient>` under the Tinyfax namespace. Each ESP32 SHALL subscribe only to its own job inbox and retain the subscription through a resumed session. Topic permissions SHALL NOT assert the sender identity. Job publish access SHALL NOT grant directory writes, delivery from another member's inbox, or another member's enrollment permission.

#### Scenario: Add a recipient without changing existing credentials

- **WHEN** Carol joins and subscribes to her inbox
- **THEN** Alice's existing browser credential can publish to Carol's inbox without changing other clients' permissions

#### Scenario: Enforce enrollment and directory boundaries

- **WHEN** Bob's browser credential attempts to submit an enrollment request as Alice, modify an approval record, or subscribe to Alice's inbox
- **THEN** the broker denies the unauthorized writes and does not deliver Alice's inbox messages to Bob, live or queued, regardless of the subscription acknowledgment
