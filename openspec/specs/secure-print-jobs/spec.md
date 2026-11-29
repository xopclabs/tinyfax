# secure-print-jobs Specification

## Purpose

Accept authorized monochrome raster jobs on the recipient ESP32 without requiring a printer.

## Requirements

### Requirement: Authenticated raster jobs

The sender SHALL encrypt the raster to the recipient and sign the canonical encrypted envelope with its browser signing key. The receiver SHALL check the recipient, sender authorization, signature, expiry, and size bounds before decrypting and SHALL validate the raster dimensions and length before acceptance. Private keys SHALL remain on the clients that generated them.

#### Scenario: Known raster fixture

- **WHEN** an approved browser sends a valid fixture to the intended receiver
- **THEN** the receiver reports job acceptance and the test sink reports the expected raster hash

#### Scenario: Invalid job

- **WHEN** a job is tampered with, unauthorized, addressed elsewhere, expired, or malformed
- **THEN** the receiver rejects it without passing a raster to the sink

### Requirement: Persistent duplicate rejection

The receiver SHALL persist the accepted job identity before reporting acceptance and SHALL retain that record until the signed expiry. It SHALL reject a new job if all 32 bench records are live, without evicting a live record. It SHALL wait for clock synchronization before processing jobs or reclaiming expired records. It need not persist the raster.

#### Scenario: Replay after reboot

- **WHEN** a previously accepted job is delivered again before expiry, including after restart
- **THEN** the receiver rejects the duplicate without passing it to the sink

#### Scenario: Replay store full

- **WHEN** all 32 records are live
- **THEN** a distinct valid job is rejected until a record expires and can be reclaimed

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
