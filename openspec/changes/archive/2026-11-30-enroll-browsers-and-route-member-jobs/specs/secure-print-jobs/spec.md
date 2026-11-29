# Spec Delta

## MODIFIED Requirements

### Requirement: Authorization from retained records

The receiver SHALL authorize each claimed sender against administrator-owned membership and the sender's complete, device-owned approved-key record. It SHALL use live updates and SHALL NOT authorize from a pre-reconnect cache. It SHALL wait a bounded time for missing current-connection records and hold at most one pending job. It SHALL reject unknown members, unapproved keys, and jobs whose required records do not arrive.

#### Scenario: Authorization changes while offline

- **WHEN** an administrator removes a sender or its printer publishes revocation of its signing key while the receiver is offline
- **THEN** the receiver rejects its queued job after reconnect, even if the job has not expired

#### Scenario: Sender printer offline

- **WHEN** a valid job arrives while the sender's printer is offline and the retained records authorize it
- **THEN** the receiver can accept the job without contacting the sender's printer

#### Scenario: Claim another member's identity

- **WHEN** a browser publishes a job claiming to be another member but cannot sign with one of that member's approved keys
- **THEN** the receiver rejects it without handing a raster to the output
